# Cardputer Classicals.de — Classical Music Streamer & Offline Player

[![CI](https://github.com/rooneypinto/Cardputer-ClassicalsDE/actions/workflows/ci.yml/badge.svg)](https://github.com/rooneypinto/Cardputer-ClassicalsDE/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/rooneypinto/Cardputer-ClassicalsDE?display_name=tag&color=10b981)](https://github.com/rooneypinto/Cardputer-ClassicalsDE/releases)
[![Website](https://img.shields.io/badge/Project-Website-8b5cf6?logo=githubpages&logoColor=white)](https://rooneypinto.github.io/Cardputer-ClassicalsDE/)
[![Hardware](https://img.shields.io/badge/Hardware-M5Stack%20Cardputer--Adv-f59e0b.svg)](#hardware--pinout)
[![Catalog](https://img.shields.io/badge/Built--in%20Catalog-1%2C225%2B%20Tracks-d4af37.svg)](#catalog-updates)
[![Audio](https://img.shields.io/badge/Audio-ES8311%20%C2%B7%203.5mm%20%C2%B7%201W%20Spk-06b6d4.svg)](#hardware--pinout)
[![GDPR](https://img.shields.io/badge/Privacy-100%25%20Local%20%C2%B7%20GDPR-22c55e.svg)](#legal-ethics--privacy-gdpr)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](./LICENSE)

**Cardputer Classicals.de** is an open-source firmware for the **M5Stack Cardputer-Adv** (ESP32-S3 + ES8311 audio codec + 3.5 mm headphone jack) that turns your pocket device into a dedicated classical music streamer and offline microSD player — preloaded with **1,225+ royalty-free recordings** from [Classicals.de](https://www.classicals.de/), a flicker-free `240 × 135` interface, and full **M5Launcher** support.

**Project Website & Interactive Preview:** [`https://rooneypinto.github.io/Cardputer-ClassicalsDE/`](https://rooneypinto.github.io/Cardputer-ClassicalsDE/) · **Source:** [`docs/index.html`](./docs/index.html)

![Cardputer Classicals.de UI Preview](./assets/preview.svg)

---

## Why Cardputer Classicals.de?

1. **Single-File Install (iOS, Android & Desktop Friendly):** The full **92-composer / 1,225-track** catalog is embedded directly in Flash (`PROGMEM`, 0 bytes extra SRAM). Upload `Cardputer-ClassicalsDE.bin` to **M5Launcher** and start listening immediately — no companion server or extra files required.
2. **Engineered for ESP32-S3 Without PSRAM:** Direct HTTPS MP3 streaming, FreeRTOS dual-core separation (Core 0 network/decode, Core 1 UI/speaker DMA), zero-heap line-by-line catalog indexing, and an **8-bit `M5Canvas` full-screen double buffer** for 100% flicker-free rendering.
3. **Stream Anywhere or Save Offline:** Listen over 2.4 GHz Wi-Fi via the built-in 1 W speaker or 3.5 mm headphones (automatic ES8311 switching), or press `D` on any track to save it to `/classicals/` on your microSD card for offline playback.

---

## How to Use

### 1. First Boot & Wi-Fi Setup
- Launch **`Cardputer-ClassicalsDE.bin`** from **M5Launcher** (or boot directly if flashed standalone).
- Press **`5`** (or navigate to **5. Wi-Fi Setup** and press `Enter`) to scan nearby 2.4 GHz networks, select your SSID, and enter your password using the physical keyboard.
- *(Alternative for iOS/Android users)*: Create a plain text file `/wifi.txt` on the root of your microSD card with your SSID on line 1 and password on line 2 — the firmware imports it into NVS automatically on boot.

### 2. Browsing & Searching the Catalog
- **Composers (`1`):** Scroll through 92 composers using `;` (up) and `.` (down), or press any letter **`A`–`Z`** to jump straight to that initial. Press `Enter` to open the composer's works and movements.
- **Search (`2`):** Type any composer name, opus number, or title (e.g., `moonlight`, `bwv`, `chopin`) and press `Enter` to search across all 1,225+ tracks.

### 3. Listening & Audio Output
- Press `Enter` on any track to start streaming on the **Now Playing** screen.
- Plugging headphones into the **3.5 mm jack** automatically routes audio from the internal 1 W speaker to your headphones via the ES8311 codec.
- After 45 seconds of inactivity, the display automatically dims to save battery while music keeps playing — pressing any key wakes the screen without triggering an accidental action.

### 4. Saving Tracks for Offline Playback (microSD)
- While on **Now Playing**, press **`D`** to download the current MP3 directly into `/classicals/` on your microSD card (with a live progress bar).
- Saved tracks display a green **`[SD]`** badge and can be played anytime without Wi-Fi from **3. Offline (SD)** in the main menu.

### 5. Updating the Catalog (Optional)
- Press **`6`** (**Sync Catalog**) while connected to Wi-Fi to fetch the latest `catalog.tsv` onto your microSD card (`/catalog.tsv`), which automatically overrides the built-in catalog.

### Keyboard Controls

| Context | Key(s) | Action |
| :--- | :--- | :--- |
| **Menus & Lists** | `;` / `.` | Move Up / Down |
| **Composers** | `A`–`Z` | Jump to letter |
| **General** | `Enter` | Open / Play |
| **General** | `` ` `` (`ESC`) or `Del` | Go Back |
| **Now Playing** | `Space` or `Enter` | Play / Pause |
| **Now Playing** | `,` / `/` (or `P` / `N`) | Previous / Next Track |
| **Now Playing** | `+` / `-` (or `;` / `.`) | Volume Up / Down |
| **Now Playing** | `D` | Save current track to microSD (Offline) |
| **Now Playing** | `S` | Toggle Shuffle |
| **Now Playing** | `X` | Stop Playback |

---

## Quick Install

### Option 1: M5Launcher (Recommended — iOS, Android, or Desktop)
1. Download **`Cardputer-ClassicalsDE.bin`** from [GitHub Releases](https://github.com/rooneypinto/Cardputer-ClassicalsDE/releases/latest) (or `dist/Cardputer-ClassicalsDE.bin`).
2. Upload it via **M5Launcher WebUI** from your phone/computer browser, or copy it to your microSD card.
3. Select **`Cardputer-ClassicalsDE.bin`** in M5Launcher to launch.

### Option 2: Standalone Flash (No Launcher)
Flash `dist/Cardputer-ClassicalsDE-Standalone.bin` at offset `0x0` using `esptool.py` or any ESP32-S3 web flasher.

### Option 3: Build from Source (PlatformIO)
```bash
# Compile firmware and export dist/*.bin
pio run

# Optional: direct USB-C flash (overwrites any existing launcher!)
pio run -t upload

# Serial monitor
pio device monitor
```

### Catalog Updates
```bash
python3 tools/scrape_catalog.py --out-dir catalog
```
Uses only the Python 3 standard library (no `pip install` required) to refresh `catalog/catalog.json` and `catalog/catalog.tsv`.

---

## Architecture

```mermaid
flowchart LR
  subgraph SRC["Classicals.de CDN"]
    CDN["library*.classicalmusicarchive.org"]
    API["classicals.de Catalog API"]
  end

  subgraph TOOL["Offline Indexer (Python 3)"]
    SCR["tools/scrape_catalog.py"]
    CAT["catalog.tsv + embedded_catalog.h"]
  end

  subgraph ESP["M5Stack Cardputer-Adv (ESP32-S3FN8, No PSRAM)"]
    CFG["ConfigManager (NVS + /wifi.txt)"]
    CATM["CatalogManager (PROGMEM / SD)"]
    NET["Core 0: AudioFileSourceHTTPS + Ring Buffer"]
    DEC["Core 0: ESP8266Audio MP3 Decoder"]
    SPK["Core 1: AudioOutputM5Speaker (ES8311)"]
    UI["Core 1: UIManager (M5Canvas 8-bit)"]
    SD["microSD (/classicals & /catalog.tsv)"]
  end

  API --> SCR --> CAT --> CATM
  CDN -->|HTTPS MP3| NET --> DEC --> SPK
  SD <--> DEC
  SD <--> CATM
  CFG --> NET
  CATM --> UI
```

### Project Structure

```text
├── .github/
│   ├── ISSUE_TEMPLATE/           # Bug & feature request templates
│   └── workflows/
│       ├── ci.yml                # PlatformIO build verification
│       └── release.yml           # Tag-triggered .bin + SHA256SUMS.txt releases
├── assets/
│   └── preview.svg               # SVG UI preview banner
├── catalog/
│   ├── catalog.json              # Full structured JSON catalog
│   └── catalog.tsv               # Compact line-oriented ESP32-S3 catalog
├── dist/
│   ├── Cardputer-ClassicalsDE.bin            # App-only binary (M5Launcher / SD / WebUI)
│   └── Cardputer-ClassicalsDE-Standalone.bin # Full merged image (offset 0x0)
├── docs/
│   ├── index.html                # Project website & interactive UI preview (GitHub Pages)
│   └── LEGAL_AND_ETHICS.md       # GDPR privacy, copyright & ethical use policy
├── src/
│   ├── main.cpp                  # Hardware init, SD mount, Wi-Fi & main loop
│   ├── app_types.h               # Hardware pins & shared data structures
│   ├── audio_output_m5speaker.h  # Triple-buffered M5Cardputer.Speaker bridge
│   ├── audio_source_https.{h,cpp}# Lightweight TLS HTTP/1.1 stream source
│   ├── audio_engine.{h,cpp}      # FreeRTOS audio task & SD downloader
│   ├── catalog_manager.{h,cpp}   # Zero-heap PROGMEM / SD TSV parser & search
│   ├── config_manager.{h,cpp}    # NVS credentials, /wifi.txt import & Wi-Fi scan
│   ├── embedded_catalog.h        # Built-in 1,225-track catalog in Flash (PROGMEM)
│   └── ui_manager.{h,cpp}        # Flicker-free M5Canvas UI & keyboard router
├── tools/
│   ├── export_bin.py             # Post-build exporter for app & standalone .bin
│   └── scrape_catalog.py         # Zero-dependency Python 3 catalog builder
├── partitions.csv                # 8 MB Flash OTA partition table
├── platformio.ini                # PlatformIO configuration (ESP32-S3)
├── CHANGELOG.md
├── CODE_OF_CONDUCT.md
├── CONTRIBUTING.md
├── LICENSE
└── SECURITY.md
```

---

## Hardware & Pinout

Designed for the **M5Stack Cardputer-Adv (K132-ADV)** (also compatible with the original Cardputer via `M5Cardputer` 1.1.1):

| Component | Specification |
| :--- | :--- |
| **MCU** | M5Stamp-S3A (`ESP32-S3FN8`, dual-core 240 MHz, 8 MB Flash, no PSRAM) |
| **Audio** | **ES8311** codec + **NS4150B** amp + 1 W speaker + **3.5 mm** auto-switching jack |
| **Display** | 1.14" ST7789V2 TFT LCD (`240 × 135`) |
| **Keyboard** | 56-key QWERTY (`TCA8418` I2C on Cardputer-Adv / IO matrix on Cardputer) |
| **microSD SPI** | `SCK=40`, `MISO=39`, `MOSI=14`, `CS=12` |

---

## Legal, Ethics & Privacy (GDPR)

We take data protection, copyright ethics, and user safety seriously:

- **100% Local-First & GDPR Compliant (EU 2016/679):** Zero personal data collection, zero analytics, zero telemetry, and zero cookies (in both the firmware and the GitHub Pages site). Wi-Fi credentials remain exclusively in your device's local NVS flash and are never sent to third parties.
- **Audio Copyright & Attribution (CC BY-NC 4.0):** This repository redistributes **no audio files** — only firmware code and metadata links to official public recordings on [Classicals.de](https://www.classicals.de/). Offline caching is strictly for personal, non-commercial listening under **CC BY-NC 4.0**. Commercial/sync licenses must be obtained directly from Classicals.de.
- **Ethical Server Use:** Catalog tooling uses polite rate-limiting, honors HTTP `429` backoff, and never bypasses access controls.
- **Hearing Safety & Independence:** Starts at a conservative default volume (`~55%`). Independent open-source project unaffiliated with M5Stack or Classicals.de.

Read the full policy in [docs/LEGAL_AND_ETHICS.md](./docs/LEGAL_AND_ETHICS.md) and [SECURITY.md](./SECURITY.md).

---

## Contributing, Credits & Licensing

Contributions are welcome! Please read [CONTRIBUTING.md](./CONTRIBUTING.md) and [CODE_OF_CONDUCT.md](./CODE_OF_CONDUCT.md).

- **Classical Music Recordings:** All audio recordings belong to **[Classicals.de](https://www.classicals.de/)** (Gregor Quendel) under **Creative Commons Attribution-NonCommercial 4.0 (CC BY-NC 4.0)** unless otherwise noted. Please support their work at [classicals.de](https://www.classicals.de/).
- **Built with:** [M5Cardputer](https://github.com/m5stack/M5Cardputer), [M5Unified](https://github.com/m5stack/M5Unified), [M5GFX](https://github.com/m5stack/M5GFX), and [ESP8266Audio](https://github.com/earlephilhower/ESP8266Audio).

> *Made using AI agents, supervised by [Rooney Pinto](https://github.com/rooneypinto).*

Firmware source code released under the [MIT License](./LICENSE). See [NOTICE](./NOTICE) for third-party audio licensing details.

---

**If Cardputer Classicals.de brings classical music to your M5Stack Cardputer-Adv, consider giving it a ⭐ on GitHub — and [open an issue](https://github.com/rooneypinto/Cardputer-ClassicalsDE/issues/new/choose) with a feature idea, a catalog suggestion or a UI improvement.**
