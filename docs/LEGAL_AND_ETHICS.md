# Legal, Ethics, Copyright & Privacy (GDPR)

This document details the legal, copyright, ethical, and data-protection principles governing **Cardputer Classicals.de**.

---

## 1. Privacy & GDPR Compliance (EU Regulation 2016/679)

**Cardputer Classicals.de** follows a strict **100% Local-First / Privacy-by-Design** architecture:

- **Zero Personal Data Collection:** Neither the firmware nor the project website (`docs/index.html`) collects, stores, transmits, or processes personal data, analytics, telemetry, crash reports, or tracking cookies.
- **Local-Only Credentials:** Wi-Fi SSIDs and passwords configured on the Cardputer-Adv are stored exclusively in the device's local ESP32 NVS flash (or read from the user's own microSD card `/wifi.txt`). They are never transmitted to any third party and can be permanently erased at any time by clearing flash memory.
- **Direct Network Connections Only:** When streaming audio, the device connects directly to the public audio servers of `classicals.de` (`library*.classicalmusicarchive.org`). When the user explicitly selects **Sync Catalog**, the device fetches `catalog.tsv` directly from GitHub Raw. No proxy, relay, or intermediary server is operated by this project.
- **Data Subject Rights:** Because this project operates no backend and holds no user data, no personal information is ever retained by the maintainer.

---

## 2. Copyright & Audio Licensing (CC BY-NC 4.0)

- **No Audio Redistribution:** This repository contains **zero MP3 or audio files**. It distributes only open-source firmware code and a lightweight metadata index pointing to official public audio URLs hosted by Classicals.de.
- **Ownership & Attribution:** All classical music recordings belong to **[Classicals.de](https://www.classicals.de/)** (Gregor Quendel) and are published under **Creative Commons Attribution-NonCommercial 4.0 International (CC BY-NC 4.0)** unless otherwise noted on the respective work page.
- **Non-Commercial Use Only:** Offline caching to a personal microSD card (`D` key) is intended strictly for personal, non-commercial listening in accordance with CC BY-NC 4.0. Any commercial, broadcast, or synchronization use requires obtaining a commercial license directly from [classicals.de](https://www.classicals.de/).

---

## 3. Ethical Indexing & Server Respect

- The optional catalog generator (`tools/scrape_catalog.py`) accesses only publicly exposed catalog metadata endpoints, identifies itself with a transparent `User-Agent`, enforces polite concurrency limits and delays, and honors HTTP `429` (`Retry-After`) rate limits without attempting to bypass access controls or paywalls.
- If the maintainers of Classicals.de ever request modifications or removal of catalog indexing, such requests will be honored promptly.

---

## 4. Hardware, Hearing Safety & Disclaimer

- **Hearing Safety:** The firmware initializes at a moderate default volume (`~55%`) with small manual step increments (`+/-`). Users should always verify volume levels before putting on 3.5 mm headphones.
- **Independent Project:** This is an independent open-source community project and is not affiliated with, endorsed by, or sponsored by **M5Stack** or **Classicals.de**.
- **Warranty Disclaimer:** The firmware is provided *"AS IS"* under the [MIT License](../LICENSE), without warranty of any kind. Users are responsible for flashing and operating firmware on their own hardware.
