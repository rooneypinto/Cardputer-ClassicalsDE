# Contributing to Cardputer Classicals.de

Thank you for your interest in contributing! Bug reports, UI/UX suggestions, catalog improvements, and pull requests are welcome.

## Development Setup

1. Install [PlatformIO Core](https://platformio.org/) (CLI or VS Code extension).
2. Clone the repository and build the firmware:
   ```bash
   pio run
   ```
3. The post-build script automatically outputs:
   - `dist/Cardputer-ClassicalsDE.bin` (load via M5Launcher on SD / WebUI)
   - `dist/Cardputer-ClassicalsDE-Standalone.bin` (standalone 0x0 flash)

## Guidelines

- **Keep SRAM usage low:** The ESP32-S3FN8 on Cardputer-Adv has no PSRAM. Avoid large heap allocations or full-screen 16-bit framebuffers so Wi-Fi + TLS + MP3 decoding stay rock-solid.
- **Respect Classicals.de:** Keep polite rate limits and proper CC BY-NC 4.0 attribution in any catalog tooling.
- **Test on hardware** whenever modifying audio, SD card, or keyboard behavior, and verify `pio run` succeeds cleanly before opening a PR.
