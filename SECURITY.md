# Security Policy

## Scope

**Cardputer Classicals.de** runs locally on the M5Stack Cardputer-Adv microcontroller.

- Wi-Fi credentials are stored locally in ESP32 NVS flash (or optionally read from `/wifi.txt` on your personal microSD card) and are never transmitted to third parties.
- The firmware connects only to `classicals.de` audio CDN servers (and the configured GitHub Raw URL when manually running **Sync Catalog**).
- Note: To stay within ESP32-S3 SRAM limits without PSRAM and avoid certificate expiration breakage on embedded devices, HTTPS streaming uses `WiFiClientSecure::setInsecure()` for public read-only audio files.

## Reporting a Vulnerability

If you discover a security issue, please open a private security advisory on GitHub or contact the maintainer directly.
