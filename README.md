# Cardputer Classicals.de — Classical Music Streamer & Offline Player

[![CI](https://github.com/rooneypinto/Cardputer-ClassicalsDE/actions/workflows/ci.yml/badge.svg)](https://github.com/rooneypinto/Cardputer-ClassicalsDE/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/rooneypinto/Cardputer-ClassicalsDE?display_name=tag&color=10b981)](https://github.com/rooneypinto/Cardputer-ClassicalsDE/releases)
[![Hardware](https://img.shields.io/badge/Hardware-M5Stack%20Cardputer--Adv-f59e0b.svg)](#hardware--pinout)
[![Catalog](https://img.shields.io/badge/Built--in%20Catalog-1%2C225%2B%20Tracks-d4af37.svg)](#catalog-updates)
[![Audio](https://img.shields.io/badge/Audio-ES8311%20%C2%B7%203.5mm%20%C2%B7%201W%20Spk-06b6d4.svg)](#hardware--pinout)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](./LICENSE)

> *Made using AI agents, supervised by [Rooney Pinto](https://github.com/rooneypinto).*

![Cardputer Classicals.de UI Preview](./assets/preview.svg)

**Cardputer Classicals.de** turns the **M5Stack Cardputer-Adv** (ESP32-S3 + ES8311 audio codec + 3.5 mm headphone jack) into a pocket classical music streamer and offline microSD player powered by the royalty-free recordings of [Classicals.de](https://www.classicals.de/).

---

## Why Cardputer Classicals.de?

1. **Zero Setup Friction (Single `.bin`, Phone-Friendly):** The full **92-composer / 1,225-track** catalog is embedded directly in Flash (`PROGMEM`, 0 bytes extra SRAM). Drop a single `Cardputer-ClassicalsDE.bin` into **M5Launcher** from iOS, Android, or desktop and start listening immediately — no extra files or companion server required.
2. **Engineered for ESP32-S3 Without PSRAM:** Direct HTTPS MP3 streaming, FreeRTOS dual-core separation (Core 0 network/decode, Core 1 UI/speaker DMA), zero-heap line-by-line catalog indexing, and an **8-bit `M5Canvas` full-screen double buffer** for 100% flicker-free rendering.
3. **Stream Anywhere or Save Offline:** Listen over 2.4 GHz Wi-Fi through the built-in 1 W speaker or 3.5 mm headphones (automatic ES8311 switching), or press `D` on any track to save it to `/classicals/` on your microSD card for offline playback.

---

## Highlights & Screens

- **Classical Concert Hall UI (240×135):** High-legibility proportional typography (`Font2` 16 px & `DejaVu12`), automatic horizontal marquee scrolling for long work titles, flicker-free double-buffered rendering, and 45-second auto-dimming to save battery.
- **7 Built-in Views:**
  1. **Composers:** Alphabetical browser with instant `A–Z` jump-to-letter shortcuts and track counts.
  2. **Search Catalog:** Type any composer, opus number, or title directly on the physical keyboard.
  3. **Offline (SD):** Browse and play recordings cached in `/classicals/` with no Wi-Fi required.
  4. **Now Playing:** Composer, auto-scrolling title, progress bar, elapsed/total time, volume indicator, `[NET]` / `[SD]` badge, shuffle toggle, and one-key offline save (`D`).
  5. **Wi-Fi Setup:** Built-in 2.4 GHz scanner + keyboard password entry saved in NVS flash (or drop a `/wifi.txt` on the microSD card).
  6. **Sync Catalog:** Fetch the latest `catalog.tsv` directly onto the microSD card over Wi-Fi.
  7. **About / License:** Firmware version, catalog stats, live free heap readout, and CC BY-NC 4.0 attribution.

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
│   ├── export_bin.py             # Post-build exporter for M5Launcher & Standalone .bin
│   └── scrape_catalog.py         # Zero-dependency Python 3 catalog builder
├── partitions.csv                # 8 MB Flash OTA partition table
├── platformio.ini                # PlatformIO configuration (ESP32-S3)
├── CHANGELOG.md
├── CONTRIBUTING.md
├── LICENSE
└── SECURITY.md
```

---

## Quick Install (M5Launcher — iOS, Android, or Desktop)

1. Download **`Cardputer-ClassicalsDE.bin`** from [Releases](https://github.com/rooneypinto/Cardputer-ClassicalsDE/releases) (or `dist/Cardputer-ClassicalsDE.bin`).
2. Upload it to your Cardputer-Adv using **M5Launcher WebUI** (from your phone or computer browser) or copy it to your microSD card.
3. Launch **`Cardputer-ClassicalsDE.bin`** from M5Launcher.
4. Go to **`5. Wi-Fi Setup`** to connect to your 2.4 GHz network (or optionally place a `/wifi.txt` file on the SD card root with SSID on line 1 and password on line 2).

> **Standalone Flash (No Launcher):** If you want a dedicated device without M5Launcher, flash `dist/Cardputer-ClassicalsDE-Standalone.bin` at offset `0x0` using `esptool` or any ESP32-S3 web flasher.

---

## Build from Source (PlatformIO)

```bash
# Compile firmware and export dist/*.bin
pio run

# Optional: direct USB-C flash (replaces any existing launcher!)
pio run -t upload

# Serial monitor
pio device monitor
```

### Catalog Updates

```bash
python3 tools/scrape_catalog.py --out-dir catalog
```

Uses only the Python 3 standard library (no `pip install` needed). It refreshes `catalog/catalog.json` and `catalog/catalog.tsv`, which can also be placed at `/catalog.tsv` on your microSD card or synced over Wi-Fi via **`6. Sync Catalog`**.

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

## Credits & Licensing

- **Classical Music Recordings:** All audio streams and recordings belong to **[Classicals.de](https://www.classicals.de/)** (Gregor Quendel) and are made available under **Creative Commons Attribution-NonCommercial 4.0 (CC BY-NC 4.0)** unless otherwise noted on the work's page. Please consider supporting Classicals.de directly at [classicals.de](https://www.classicals.de/).
- **Firmware Source Code:** Licensed under the [MIT License](./LICENSE).
