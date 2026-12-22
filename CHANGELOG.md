# Changelog

All notable changes to **Cardputer Classicals.de** will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [1.0.0] - 2026-12-22

### Added
- Initial public-ready release for **M5Stack Cardputer-Adv** (ESP32-S3FN8 + ES8311 + 3.5 mm headphone jack).
- Direct HTTPS MP3 streaming from `classicals.de` audio servers via lightweight `AudioFileSourceHTTPS` + FreeRTOS dual-core audio pipeline (`ESP8266Audio` + triple-buffered `AudioOutputM5Speaker`).
- Embedded **92-composer / 351-work / 1,225-track** catalog in Flash (`PROGMEM`) with zero-heap line-by-line reader, plus optional `/catalog.tsv` microSD override and Wi-Fi sync.
- Offline microSD playback (`/classicals/`) with one-key track download (`D`) and progress bar.
- Flicker-free 8-bit `M5Canvas` double-buffered UI (`240 × 135`) with larger proportional fonts (`Font2` 16 px & `DejaVu12`), automatic horizontal marquee scrolling, `A–Z` composer jump, live keyboard search, and 45-second backlight auto-dimmer.
- On-device 2.4 GHz Wi-Fi scanner + NVS credential persistence + `/wifi.txt` / `/wifi.json` SD import.
- Automated export of `Cardputer-ClassicalsDE.bin` (app-only for M5Launcher / SD / WebUI) and `Cardputer-ClassicalsDE-Standalone.bin` (merged 0x0 image).
- Zero-dependency Python 3 catalog scraper (`tools/scrape_catalog.py`) and GitHub Actions CI/Release workflows.
