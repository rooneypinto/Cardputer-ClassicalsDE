#!/usr/bin/env python3
"""
Classicals.de Catalog Generator for M5Stack Cardputer-Adv.

Fetches the public composer index and playlist bundles from classicals.de
and generates:
  1. catalog/catalog.json  - Structured JSON catalog (for GitHub/web/tools)
  2. catalog/catalog.tsv   - Compact line-oriented catalog for low-RAM ESP32-S3
                             streaming/microSD lookup (zero JSON DOM overhead)

All recordings belong to Classicals.de (Gregor Quendel) and are licensed under
Creative Commons Attribution-NonCommercial 4.0 (CC BY-NC 4.0) unless noted
otherwise at https://www.classicals.de/.
"""

from __future__ import annotations

import argparse
import concurrent.futures
import json
import re
import sys
import time
import unicodedata
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path
from typing import Any

HOME_URL = "https://www.classicals.de/"
COMPOSERS_URL = (
    "https://www.classicals.de/wp-content/uploads/classicals/static/composer-cards.json"
)
PLAYLIST_BUNDLE_URL = (
    "https://www.classicals.de/wp-json/classicals/v1/composer-playlists/{slug}"
)
USER_AGENT = "Cardputer-ClassicalsDE-CatalogBot/1.0 (+https://github.com/)"


def fetch_text(url: str, timeout: int = 20, retries: int = 6) -> str:
    last_err: Exception | None = None
    for attempt in range(retries):
        req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
        try:
            with urllib.request.urlopen(req, timeout=timeout) as resp:
                return resp.read().decode("utf-8", errors="replace")
        except urllib.error.HTTPError as err:
            last_err = err
            if err.code == 429:
                retry_after = err.headers.get("Retry-After")
                wait = float(retry_after) if retry_after and retry_after.isdigit() else (2.5 * (attempt + 1))
                time.sleep(min(wait, 15.0))
            elif 500 <= err.code < 600:
                time.sleep(1.0 * (attempt + 1))
            else:
                break
        except (urllib.error.URLError, TimeoutError) as err:
            last_err = err
            time.sleep(1.0 * (attempt + 1))
    raise RuntimeError(f"Failed to fetch {url}: {last_err}")


def fetch_json(url: str, timeout: int = 20) -> Any:
    return json.loads(fetch_text(url, timeout=timeout))


def head_ok(url: str, timeout: int = 15) -> tuple[bool, int, str]:
    req = urllib.request.Request(
        url, method="HEAD", headers={"User-Agent": USER_AGENT}
    )
    try:
        with urllib.request.urlopen(req, timeout=timeout) as resp:
            ctype = resp.headers.get("Content-Type", "")
            return (200 <= resp.status < 300, resp.status, ctype)
    except urllib.error.HTTPError as err:
        return (False, err.code, "")
    except Exception:
        return (False, 0, "")


def extract_resident_config(home_html: str) -> tuple[list[str], dict[str, str]]:
    match = re.search(r"RESIDENT\s*=\s*(\{.*?\});", home_html, re.S)
    if not match:
        return (
            [
                "https://library3.classicalmusicarchive.org",
                "https://library2.classicalmusicarchive.org",
            ],
            {},
        )
    data = json.loads(match.group(1))
    servers = data.get("servers") or [
        "https://library3.classicalmusicarchive.org",
        "https://library2.classicalmusicarchive.org",
    ]
    overrides = data.get("overrides") or {}
    return servers, overrides


def normalize_key(path: str) -> str:
    try:
        return urllib.parse.unquote(path)
    except Exception:
        return path


def sanitize_tsv(text: str) -> str:
    # Keep printable text clean and strip tabs/newlines for TSV safety.
    text = text.replace("\t", " ").replace("\r", " ").replace("\n", " ")
    text = re.sub(r"\s+", " ", text).strip()
    return text


def ascii_fold(text: str) -> str:
    """Create ASCII-friendly display fallback while preserving readability."""
    replacements = {
        "–": "-",
        "—": "-",
        "’": "'",
        "‘": "'",
        "“": '"',
        "”": '"',
        "…": "...",
        "ß": "ss",
        "ø": "o",
        "Ø": "O",
        "ł": "l",
        "Ł": "L",
        "đ": "d",
        "Đ": "D",
    }
    for src, dst in replacements.items():
        text = text.replace(src, dst)
    nfkd = unicodedata.normalize("NFKD", text)
    return "".join(ch for ch in nfkd if not unicodedata.combining(ch))


def fetch_composer_tracks(
    slug: str,
    meta: dict[str, Any],
    servers: list[str],
    overrides: dict[str, str],
    delay: float = 0.0,
) -> tuple[str, dict[str, Any]]:
    if delay > 0:
        time.sleep(delay)
    url = PLAYLIST_BUNDLE_URL.format(slug=slug)
    bundle = fetch_json(url)
    playlists = bundle.get("playlists") or {}
    composer_name = sanitize_tsv(meta.get("name") or slug)
    composer_dates = sanitize_tsv(meta.get("dates") or "")

    works_out = []
    for pl_key, pl_data in playlists.items():
        if not isinstance(pl_data, dict):
            continue
        work_title = sanitize_tsv(pl_data.get("work_title") or "")
        tracks_raw = pl_data.get("tracks") or []
        norm_key = normalize_key(pl_key)
        server = overrides.get(norm_key) or overrides.get(pl_key) or servers[0]

        tracks_out = []
        for t in tracks_raw:
            mp3_path = (t.get("mp3") or "").strip()
            if not mp3_path:
                continue
            if mp3_path.startswith("http://") or mp3_path.startswith("https://"):
                parsed = urllib.parse.urlsplit(mp3_path)
                track_server = f"{parsed.scheme}://{parsed.netloc}"
                rel_path = parsed.path
            else:
                track_server = server
                rel_path = mp3_path if mp3_path.startswith("/") else "/" + mp3_path

            title = sanitize_tsv(t.get("title") or work_title or "Untitled")
            duration = int(round(float(t.get("duration_seconds") or 0)))
            tracks_out.append(
                {
                    "title": title,
                    "duration": duration,
                    "server": track_server,
                    "path": rel_path,
                }
            )
        if tracks_out:
            works_out.append(
                {
                    "title": work_title,
                    "tracks": tracks_out,
                }
            )

    return slug, {
        "slug": slug,
        "name": composer_name,
        "dates": composer_dates,
        "works": works_out,
    }


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Build Classicals.de catalog for M5Stack Cardputer-Adv."
    )
    parser.add_argument(
        "--out-dir",
        type=Path,
        default=Path("catalog"),
        help="Output directory (default: catalog)",
    )
    parser.add_argument(
        "--limit",
        type=int,
        default=0,
        help="Optional limit on number of composers (0 = all)",
    )
    parser.add_argument(
        "--workers",
        type=int,
        default=2,
        help="Parallel HTTP workers (default: 2 to avoid HTTP 429)",
    )
    parser.add_argument(
        "--delay",
        type=float,
        default=0.2,
        help="Polite delay in seconds before each composer fetch (default: 0.2)",
    )
    parser.add_argument(
        "--verify-sample",
        type=int,
        default=5,
        help="Verify N random/spread MP3 URLs via HTTP HEAD (default: 5)",
    )
    args = parser.parse_args()

    print("Fetching homepage server configuration...")
    home_html = fetch_text(HOME_URL)
    servers, overrides = extract_resident_config(home_html)
    print(f"  Default servers: {servers}")
    print(f"  Dedicated server overrides: {len(overrides)}")

    print("Fetching composer index...")
    composers_raw = fetch_json(COMPOSERS_URL)
    slugs = sorted(composers_raw.keys())
    if args.limit > 0:
        slugs = slugs[: args.limit]
    print(f"  Found {len(slugs)} composers to index.")

    composers_data: list[dict[str, Any]] = []
    errors: list[tuple[str, str]] = []

    with concurrent.futures.ThreadPoolExecutor(max_workers=args.workers) as pool:
        future_map = {
            pool.submit(
                fetch_composer_tracks,
                slug,
                composers_raw[slug],
                servers,
                overrides,
                args.delay,
            ): slug
            for slug in slugs
        }
        done_count = 0
        for fut in concurrent.futures.as_completed(future_map):
            slug = future_map[fut]
            done_count += 1
            try:
                _, item = fut.result()
                if item["works"]:
                    composers_data.append(item)
            except Exception as err:
                errors.append((slug, str(err)))
            if done_count % 20 == 0 or done_count == len(slugs):
                print(f"  Processed {done_count}/{len(slugs)} composers...")

    composers_data.sort(key=lambda c: ascii_fold(c["name"]).lower())

    # Collect unique servers in deterministic order
    server_list: list[str] = list(servers)
    for c in composers_data:
        for w in c["works"]:
            for t in w["tracks"]:
                if t["server"] not in server_list:
                    server_list.append(t["server"])
    server_idx = {s: i for i, s in enumerate(server_list)}

    total_works = sum(len(c["works"]) for c in composers_data)
    total_tracks = sum(
        len(w["tracks"]) for c in composers_data for w in c["works"]
    )
    print(
        f"Indexed {len(composers_data)} composers, {total_works} works, {total_tracks} tracks "
        f"({len(errors)} errors)."
    )
    if errors:
        for slug, msg in errors[:10]:
            print(f"  WARN [{slug}]: {msg}", file=sys.stderr)

    args.out_dir.mkdir(parents=True, exist_ok=True)

    # 1. Write structured JSON
    json_out = {
        "schema": 1,
        "source": "https://www.classicals.de/",
        "license": "CC BY-NC 4.0 (unless otherwise stated on classicals.de)",
        "generated_at": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "servers": server_list,
        "stats": {
            "composers": len(composers_data),
            "works": total_works,
            "tracks": total_tracks,
        },
        "composers": [
            {
                "slug": c["slug"],
                "name": c["name"],
                "dates": c["dates"],
                "works": [
                    {
                        "title": w["title"],
                        "tracks": [
                            {
                                "title": t["title"],
                                "duration": t["duration"],
                                "s": server_idx[t["server"]],
                                "path": t["path"],
                            }
                            for t in w["tracks"]
                        ],
                    }
                    for w in c["works"]
                ],
            }
            for c in composers_data
        ],
    }
    json_path = args.out_dir / "catalog.json"
    json_path.write_text(
        json.dumps(json_out, ensure_ascii=False, separators=(",", ":")),
        encoding="utf-8",
    )

    # 2. Write compact ESP32-S3 TSV (ASCII-folded display names for built-in TFT font)
    # Format:
    #   #CLASSICALS_TSV\t1
    #   #SERVERS\t<url0>\t<url1>\t...
    #   C\t<composer_name>\t<dates>
    #   T\t<work_title>\t<track_title>\t<duration_sec>\t<server_idx>\t<mp3_path>
    tsv_lines = [
        "#CLASSICALS_TSV\t1",
        "#SERVERS\t" + "\t".join(server_list),
    ]
    all_urls: list[str] = []
    for c in composers_data:
        c_name = sanitize_tsv(ascii_fold(c["name"]))
        c_dates = sanitize_tsv(ascii_fold(c["dates"]))
        tsv_lines.append(f"C\t{c_name}\t{c_dates}")
        for w in c["works"]:
            w_title = sanitize_tsv(ascii_fold(w["title"]))
            for t in w["tracks"]:
                t_title = sanitize_tsv(ascii_fold(t["title"]))
                s_i = server_idx[t["server"]]
                tsv_lines.append(
                    f"T\t{w_title}\t{t_title}\t{t['duration']}\t{s_i}\t{t['path']}"
                )
                all_urls.append(f"{t['server']}{t['path']}")

    tsv_path = args.out_dir / "catalog.tsv"
    tsv_path.write_text("\n".join(tsv_lines) + "\n", encoding="utf-8")

    print(
        f"Wrote {json_path} ({json_path.stat().st_size / 1024:.1f} KB) and "
        f"{tsv_path} ({tsv_path.stat().st_size / 1024:.1f} KB)."
    )

    # Optional HTTP HEAD spot check
    if args.verify_sample > 0 and all_urls:
        step = max(1, len(all_urls) // args.verify_sample)
        samples = all_urls[::step][: args.verify_sample]
        print(f"Verifying {len(samples)} sample MP3 URLs via HTTP HEAD...")
        ok_count = 0
        for u in samples:
            ok, status, ctype = head_ok(u)
            mark = "OK" if ok else "FAIL"
            print(f"  [{mark}] HTTP {status} ({ctype}) -> {u[:90]}")
            if ok:
                ok_count += 1
        if ok_count < len(samples):
            print("WARNING: Some sample URLs failed verification!", file=sys.stderr)
            return 1

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
