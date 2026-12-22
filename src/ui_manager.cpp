#include "ui_manager.h"

#include <M5Cardputer.h>

// Classical Concert Hall palette (RGB565)
static constexpr uint16_t COL_BG        = 0x1082; // Deep obsidian charcoal (#121116)
static constexpr uint16_t COL_PANEL     = 0x18E4; // Dark slate panel (#1C1B22)
static constexpr uint16_t COL_GOLD      = 0xD566; // Warm antique gold (#D4AF37)
static constexpr uint16_t COL_GOLD_DIM  = 0x7B23; // Muted bronze
static constexpr uint16_t COL_TEXT      = 0xF79C; // Ivory white (#F5F0E6)
static constexpr uint16_t COL_MUTED     = 0x8C52; // Muted slate (#8E8A98)
static constexpr uint16_t COL_GREEN     = 0x3669; // Soft emerald
static constexpr uint16_t COL_RED       = 0xE228; // Soft crimson
static constexpr uint16_t COL_SEL_BG    = 0x2946; // Highlighted row

static constexpr int SCREEN_W = 240;
static constexpr int SCREEN_H = 135;
static constexpr int HEADER_H = 22;
static constexpr int FOOTER_H = 14;
static constexpr uint32_t kDimTimeoutMs = 45000;

static const char* const kHomeItems[] = {
    "1. Composers",
    "2. Search Catalog",
    "3. Offline (SD)",
    "4. Now Playing",
    "5. Wi-Fi Setup",
    "6. Sync Catalog",
    "7. About / License",
};
static constexpr int kHomeCount = sizeof(kHomeItems) / sizeof(kHomeItems[0]);

UIManager::UIManager(ConfigManager& config, CatalogManager& catalog, AudioEngine& audio)
    : _config(config), _catalog(catalog), _audio(audio) {}

void UIManager::begin() {
    M5Cardputer.Display.setRotation(1);
    M5Cardputer.Display.setBrightness(185);
    M5Cardputer.Display.setTextWrap(false);
    M5Cardputer.Display.fillScreen(COL_BG);
    _lastActivityMs = millis();
    _marqueeStartMs = _lastActivityMs;
    _dirty = true;
}

void UIManager::showToast(const String& msg, uint16_t color, uint32_t durationMs) {
    _toastMsg = msg;
    _toastColor = color;
    _toastUntilMs = millis() + durationMs;
    _dirty = true;
}

void UIManager::wakeScreen() {
    _lastActivityMs = millis();
    if (_screenDimmed) {
        _screenDimmed = false;
        M5Cardputer.Display.setBrightness(185);
        _dirty = true;
    }
}

void UIManager::checkScreenDimmer() {
    if (!_screenDimmed && (millis() - _lastActivityMs) > kDimTimeoutMs) {
        _screenDimmed = true;
        M5Cardputer.Display.setBrightness(12);
    }
}

void UIManager::openScreen(ScreenId next) {
    _screen = next;
    _marqueeStartMs = millis();
    _dirty = true;
}

void UIManager::update() {
    handleKeyboard();
    checkTrackAutoAdvance();
    checkScreenDimmer();

    uint32_t now = millis();
    // Periodic refresh for Now Playing (time/marquee) and list marquee scrolling
    bool periodicRefresh = false;
    if (!_screenDimmed) {
        if (_screen == ScreenId::NOW_PLAYING && (now - _lastRenderMs >= 350)) {
            periodicRefresh = true;
        } else if ((_screen == ScreenId::COMPOSERS || _screen == ScreenId::TRACKS || _screen == ScreenId::OFFLINE)
                   && (now - _lastRenderMs >= 450)) {
            periodicRefresh = true;
        }
    }

    if (_toastMsg.length() > 0 && now >= _toastUntilMs) {
        _toastMsg = "";
        _dirty = true;
    }

    if (_dirty || periodicRefresh) {
        render();
        _dirty = false;
        _lastRenderMs = now;
    }
}

void UIManager::checkTrackAutoAdvance() {
    PlayerStatus st = _audio.getStatus();
    if (st.trackFinished) {
        _audio.clearTrackFinishedFlag();
        if (!_playQueue.empty()) {
            playNextTrack();
        }
        _dirty = true;
    }
}

void UIManager::playTrackFromQueue(size_t idx) {
    if (idx >= _playQueue.size()) return;
    _playQueueIdx = idx;
    const TrackItem& t = _playQueue[idx];

    if (t.isOfflineOnly || (t.localPath[0] != '\0' && _catalog.isTrackCached(t))) {
        String path = (t.localPath[0] != '\0') ? String(t.localPath) : _catalog.buildCachePath(t);
        _audio.playFile(path, t.durationSec);
        openScreen(ScreenId::NOW_PLAYING);
        return;
    }

    if (!_config.isWifiConnected()) {
        showToast("No Wi-Fi! Open Wi-Fi Setup", COL_RED, 2500);
        return;
    }

    String url = _catalog.resolveTrackUrl(t);
    if (url.length() == 0) {
        showToast("Invalid track URL", COL_RED, 2000);
        return;
    }
    _audio.playUrl(url, t.durationSec);
    openScreen(ScreenId::NOW_PLAYING);
}

void UIManager::playNextTrack() {
    if (_playQueue.empty()) return;
    size_t nextIdx;
    if (_config.getShuffle() && _playQueue.size() > 1) {
        nextIdx = static_cast<size_t>(esp_random() % _playQueue.size());
        if (nextIdx == _playQueueIdx) nextIdx = (nextIdx + 1) % _playQueue.size();
    } else {
        nextIdx = (_playQueueIdx + 1) % _playQueue.size();
    }
    playTrackFromQueue(nextIdx);
}

void UIManager::playPrevTrack() {
    if (_playQueue.empty()) return;
    size_t prevIdx = (_playQueueIdx == 0) ? (_playQueue.size() - 1) : (_playQueueIdx - 1);
    playTrackFromQueue(prevIdx);
}

void UIManager::downloadCurrentTrack() {
    if (_playQueue.empty() || _playQueueIdx >= _playQueue.size()) return;
    if (!_catalog.isSdMounted()) {
        showToast("Insert microSD to save", COL_RED, 2500);
        return;
    }
    TrackItem& t = _playQueue[_playQueueIdx];
    if (t.isOfflineOnly || _catalog.isTrackCached(t)) {
        showToast("Already saved on SD", COL_GREEN, 1800);
        return;
    }
    if (!_config.isWifiConnected()) {
        showToast("Connect Wi-Fi first", COL_RED, 2000);
        return;
    }

    String url = _catalog.resolveTrackUrl(t);
    String dest = _catalog.buildCachePath(t);
    if (url.length() == 0) return;

    auto& d = M5Cardputer.Display;
    d.fillRect(0, HEADER_H + 1, SCREEN_W, SCREEN_H - HEADER_H - FOOTER_H - 1, COL_BG);
    d.setFont(&fonts::Font2);
    d.setTextColor(COL_GOLD, COL_BG);
    d.setCursor(10, 32);
    d.print("Saving to microSD...");
    d.setFont(&fonts::DejaVu12);
    d.setTextColor(COL_TEXT, COL_BG);
    d.setCursor(10, 54);
    d.print(fitTextToWidth(t.title, SCREEN_W - 20));

    bool ok = _audio.downloadToSD(url, dest, [](uint32_t done, uint32_t total) {
        auto& disp = M5Cardputer.Display;
        int barW = SCREEN_W - 24;
        disp.drawRect(12, 76, barW, 12, COL_GOLD_DIM);
        int fill = (total > 0) ? static_cast<int>((static_cast<uint64_t>(done) * (barW - 2)) / total) : 0;
        if (fill > barW - 2) fill = barW - 2;
        if (fill > 0) disp.fillRect(13, 77, fill, 10, COL_GOLD);

        disp.fillRect(12, 94, 216, 18, COL_BG);
        disp.setFont(&fonts::DejaVu12);
        disp.setTextColor(COL_MUTED, COL_BG);
        disp.setCursor(12, 95);
        if (total > 0) {
            disp.printf("%lu / %lu KB", done / 1024, total / 1024);
        } else {
            disp.printf("%lu KB", done / 1024);
        }
    });

    if (ok) {
        strlcpy(t.localPath, dest.c_str(), sizeof(t.localPath));
        showToast("Saved! Playing offline", COL_GREEN, 2000);
        _audio.playFile(dest, t.durationSec);
    } else {
        showToast("Download failed", COL_RED, 2500);
    }
    _dirty = true;
}

void UIManager::runCatalogSync() {
    if (!_catalog.isSdMounted()) {
        showToast("microSD required for sync", COL_RED, 2500);
        return;
    }
    if (!_config.isWifiConnected()) {
        showToast("Connect Wi-Fi first", COL_RED, 2500);
        return;
    }

    _audio.stop();
    openScreen(ScreenId::SYNC_CATALOG);
    render();

    bool ok = _catalog.syncCatalogFromUrl(_config.getCatalogUrl(), [](uint32_t bytes) {
        auto& d = M5Cardputer.Display;
        d.fillRect(12, 74, 216, 20, COL_BG);
        d.setFont(&fonts::Font2);
        d.setTextColor(COL_GOLD, COL_BG);
        d.setCursor(12, 74);
        d.printf("Downloaded: %lu KB", bytes / 1024);
    });

    if (ok) {
        showToast("Catalog synced!", COL_GREEN, 2500);
    } else {
        showToast("Sync failed (check URL)", COL_RED, 3000);
    }
    openScreen(ScreenId::HOME);
}

void UIManager::startWifiScan() {
    openScreen(ScreenId::WIFI_LIST);
    auto& d = M5Cardputer.Display;
    d.fillScreen(COL_BG);
    drawHeader("Wi-Fi Setup");
    d.setFont(&fonts::Font2);
    d.setTextColor(COL_GOLD, COL_BG);
    d.setCursor(14, 54);
    d.print("Scanning 2.4 GHz...");
    _wifiList = _config.scanNetworks();
    _wifiCursor = 0;
    _dirty = true;
}

void UIManager::handleKeyboard() {
    if (!M5Cardputer.Keyboard.isChange() || !M5Cardputer.Keyboard.isPressed()) {
        return;
    }

    // First keypress while dimmed only wakes the display
    if (_screenDimmed) {
        wakeScreen();
        return;
    }
    wakeScreen();

    Keyboard_Class::KeysState status = M5Cardputer.Keyboard.keysState();
    char ch = status.word.empty() ? '\0' : status.word[0];

    bool isUp = (ch == ';') || (status.fn && ch == ';');
    bool isDown = (ch == '.') || (status.fn && ch == '.');
    bool isLeft = (ch == ',') || (status.fn && ch == ',');
    bool isRight = (ch == '/') || (status.fn && ch == '/');
    bool isBack = (ch == '`') || (status.fn && ch == '`');

    // Text input screens (SEARCH and WIFI_PASS)
    if (_screen == ScreenId::SEARCH || _screen == ScreenId::WIFI_PASS) {
        String& buf = (_screen == ScreenId::SEARCH) ? _searchQuery : _wifiPassInput;
        if (isBack) {
            openScreen(_screen == ScreenId::SEARCH ? ScreenId::HOME : ScreenId::WIFI_LIST);
            return;
        }
        if (status.del && buf.length() > 0) {
            buf.remove(buf.length() - 1);
            _dirty = true;
            return;
        }
        if (status.enter) {
            if (_screen == ScreenId::SEARCH) {
                _catalog.searchTracks(_searchQuery, _activeTracks, 40);
                _trackCursor = 0;
                _prevTrackSource = ScreenId::SEARCH;
                openScreen(ScreenId::TRACKS);
            } else {
                _config.saveWifiCredentials(_selectedSsid, _wifiPassInput);
                auto& d = M5Cardputer.Display;
                d.fillRect(0, HEADER_H + 1, SCREEN_W, SCREEN_H - HEADER_H - FOOTER_H - 1, COL_BG);
                d.setFont(&fonts::Font2);
                d.setTextColor(COL_GOLD, COL_BG);
                d.setCursor(12, 54);
                d.print(fitTextToWidth("Connecting " + _selectedSsid + "...", SCREEN_W - 24));
                if (_config.connectWifi(12000)) {
                    showToast("Wi-Fi Connected!", COL_GREEN, 2000);
                } else {
                    showToast("Wi-Fi Connect Failed", COL_RED, 2500);
                }
                openScreen(ScreenId::HOME);
            }
            return;
        }
        for (char c : status.word) {
            if (c >= 32 && c <= 126 && buf.length() < 48) {
                buf += c;
                _dirty = true;
            }
        }
        return;
    }

    // Navigation screens
    switch (_screen) {
        case ScreenId::HOME: {
            if (isUp) {
                _homeCursor = (_homeCursor - 1 + kHomeCount) % kHomeCount;
                _dirty = true;
            } else if (isDown) {
                _homeCursor = (_homeCursor + 1) % kHomeCount;
                _dirty = true;
            } else if (ch >= '1' && ch <= '7') {
                _homeCursor = ch - '1';
                status.enter = true;
            }
            if (status.enter) {
                switch (_homeCursor) {
                    case 0: openScreen(ScreenId::COMPOSERS); break;
                    case 1: _searchQuery = ""; openScreen(ScreenId::SEARCH); break;
                    case 2:
                        _catalog.getOfflineTracks(_activeTracks);
                        _trackCursor = 0;
                        _prevTrackSource = ScreenId::OFFLINE;
                        openScreen(ScreenId::OFFLINE);
                        break;
                    case 3: openScreen(ScreenId::NOW_PLAYING); break;
                    case 4: startWifiScan(); break;
                    case 5: runCatalogSync(); break;
                    case 6: openScreen(ScreenId::ABOUT); break;
                }
            }
            break;
        }

        case ScreenId::COMPOSERS: {
            int n = static_cast<int>(_catalog.getComposerCount());
            if (isBack || status.del) {
                openScreen(ScreenId::HOME);
            } else if (isUp && n > 0) {
                _composerCursor = (_composerCursor - 1 + n) % n;
                _marqueeStartMs = millis();
                _dirty = true;
            } else if (isDown && n > 0) {
                _composerCursor = (_composerCursor + 1) % n;
                _marqueeStartMs = millis();
                _dirty = true;
            } else if (status.enter && n > 0) {
                _selectedComposerIdx = _composerCursor;
                _catalog.getTracksForComposer(static_cast<size_t>(_composerCursor), _activeTracks);
                _trackCursor = 0;
                _prevTrackSource = ScreenId::COMPOSERS;
                openScreen(ScreenId::TRACKS);
            } else if (isalpha(static_cast<unsigned char>(ch)) && n > 0) {
                char target = static_cast<char>(tolower(static_cast<unsigned char>(ch)));
                const auto& comps = _catalog.getComposers();
                for (int i = 0; i < n; ++i) {
                    if (tolower(static_cast<unsigned char>(comps[i].name[0])) >= target) {
                        _composerCursor = i;
                        _marqueeStartMs = millis();
                        _dirty = true;
                        break;
                    }
                }
            }
            break;
        }

        case ScreenId::TRACKS:
        case ScreenId::OFFLINE: {
            int n = static_cast<int>(_activeTracks.size());
            if (isBack || status.del) {
                if (_screen == ScreenId::OFFLINE) {
                    openScreen(ScreenId::HOME);
                } else {
                    openScreen(_prevTrackSource == ScreenId::SEARCH ? ScreenId::SEARCH : ScreenId::COMPOSERS);
                }
            } else if (isUp && n > 0) {
                _trackCursor = (_trackCursor - 1 + n) % n;
                _marqueeStartMs = millis();
                _dirty = true;
            } else if (isDown && n > 0) {
                _trackCursor = (_trackCursor + 1) % n;
                _marqueeStartMs = millis();
                _dirty = true;
            } else if (status.enter && n > 0) {
                _playQueue = _activeTracks;
                playTrackFromQueue(static_cast<size_t>(_trackCursor));
            }
            break;
        }

        case ScreenId::NOW_PLAYING: {
            if (isBack || status.del) {
                openScreen(ScreenId::HOME);
            } else if (ch == ' ' || status.enter) {
                _audio.togglePause();
                _dirty = true;
            } else if (isLeft || ch == 'p' || ch == 'P') {
                playPrevTrack();
            } else if (isRight || ch == 'n' || ch == 'N') {
                playNextTrack();
            } else if (ch == '+' || ch == '=' || isUp) {
                _audio.adjustVolume(16);
                _config.saveVolume(_audio.getVolume());
                _dirty = true;
            } else if (ch == '-' || ch == '_' || isDown) {
                _audio.adjustVolume(-16);
                _config.saveVolume(_audio.getVolume());
                _dirty = true;
            } else if (ch == 's' || ch == 'S') {
                bool sh = !_config.getShuffle();
                _config.saveShuffle(sh);
                showToast(sh ? "Shuffle: ON" : "Shuffle: OFF", COL_GOLD, 1200);
            } else if (ch == 'd' || ch == 'D') {
                downloadCurrentTrack();
            } else if (ch == 'x' || ch == 'X') {
                _audio.stop();
                showToast("Stopped", COL_MUTED, 1000);
            }
            break;
        }

        case ScreenId::WIFI_LIST: {
            int n = static_cast<int>(_wifiList.size());
            if (isBack || status.del) {
                openScreen(ScreenId::HOME);
            } else if (ch == 'r' || ch == 'R') {
                startWifiScan();
            } else if (isUp && n > 0) {
                _wifiCursor = (_wifiCursor - 1 + n) % n;
                _dirty = true;
            } else if (isDown && n > 0) {
                _wifiCursor = (_wifiCursor + 1) % n;
                _dirty = true;
            } else if (status.enter && n > 0) {
                _selectedSsid = _wifiList[_wifiCursor].ssid;
                _wifiPassInput = "";
                openScreen(ScreenId::WIFI_PASS);
            }
            break;
        }

        case ScreenId::ABOUT:
        case ScreenId::SYNC_CATALOG:
            if (isBack || status.del || status.enter) {
                openScreen(ScreenId::HOME);
            }
            break;

        default:
            break;
    }
}

String UIManager::formatTime(uint32_t sec) {
    char buf[16];
    uint32_t m = sec / 60;
    uint32_t s = sec % 60;
    snprintf(buf, sizeof(buf), "%02lu:%02lu", static_cast<unsigned long>(m), static_cast<unsigned long>(s));
    return String(buf);
}

String UIManager::fitTextToWidth(const String& s, int maxPx) {
    auto& d = M5Cardputer.Display;
    if (d.textWidth(s) <= maxPx) return s;

    String out = s;
    const String dots = "..";
    int dotsW = d.textWidth(dots);
    while (out.length() > 1 && d.textWidth(out) + dotsW > maxPx) {
        out.remove(out.length() - 1);
    }
    return out + dots;
}

void UIManager::drawScrollingText(const String& s, int x, int y, int maxPx, uint16_t fg, uint16_t bg) {
    auto& d = M5Cardputer.Display;
    d.setTextColor(fg, bg);

    if (d.textWidth(s) <= maxPx) {
        d.setCursor(x, y);
        d.print(s);
        return;
    }

    // Pause 1.2s at start, then scroll 1 character every 350ms, wrap cleanly
    uint32_t elapsed = millis() - _marqueeStartMs;
    size_t shift = 0;
    if (elapsed > 1200) {
        String padded = s + "   *   ";
        shift = ((elapsed - 1200) / 350) % padded.length();
        String rotated = padded.substring(shift) + padded.substring(0, shift);
        // Trim to fit maxPx without trailing dots while scrolling
        while (rotated.length() > 1 && d.textWidth(rotated) > maxPx) {
            rotated.remove(rotated.length() - 1);
        }
        d.setCursor(x, y);
        d.print(rotated);
        return;
    }

    d.setCursor(x, y);
    d.print(fitTextToWidth(s, maxPx));
}

void UIManager::drawHeader(const char* title) {
    auto& d = M5Cardputer.Display;
    d.fillRect(0, 0, SCREEN_W, HEADER_H, COL_PANEL);
    d.drawFastHLine(0, HEADER_H, SCREEN_W, COL_GOLD_DIM);

    // Right-side status badges (compact Font0)
    d.setFont(&fonts::Font0);
    d.setTextSize(1);
    int rx = SCREEN_W - 5;
    bool wifiOk = _config.isWifiConnected();
    const char* wifiTag = wifiOk ? "WIFI" : "NO-W";
    rx -= 26;
    d.setTextColor(wifiOk ? COL_GREEN : COL_RED, COL_PANEL);
    d.setCursor(rx, 7);
    d.print(wifiTag);

    if (_catalog.isSdMounted()) {
        rx -= 18;
        d.setTextColor(COL_GOLD, COL_PANEL);
        d.setCursor(rx, 7);
        d.print("SD");
    }

    // Crisp DejaVu12 header title
    d.setFont(&fonts::DejaVu12);
    d.setTextColor(COL_GOLD, COL_PANEL);
    d.setCursor(6, 5);
    d.print(fitTextToWidth(String(title), rx - 12));
}

void UIManager::drawFooter(const char* hint) {
    auto& d = M5Cardputer.Display;
    d.fillRect(0, SCREEN_H - FOOTER_H, SCREEN_W, FOOTER_H, COL_PANEL);
    d.drawFastHLine(0, SCREEN_H - FOOTER_H, SCREEN_W, COL_GOLD_DIM);
    d.setFont(&fonts::Font0);
    d.setTextSize(1);
    d.setTextColor(COL_MUTED, COL_PANEL);
    d.setCursor(5, SCREEN_H - 10);
    d.print(fitTextToWidth(String(hint), SCREEN_W - 10));
}

void UIManager::render() {
    auto& d = M5Cardputer.Display;
    d.fillRect(0, HEADER_H + 1, SCREEN_W, SCREEN_H - HEADER_H - FOOTER_H - 1, COL_BG);

    switch (_screen) {
        case ScreenId::HOME:         drawHome(); break;
        case ScreenId::COMPOSERS:    drawComposers(); break;
        case ScreenId::TRACKS:
            drawTracks(_prevTrackSource == ScreenId::SEARCH
                ? "Search Results"
                : (_selectedComposerIdx >= 0 ? _catalog.getComposers()[_selectedComposerIdx].name : "Tracks"));
            break;
        case ScreenId::OFFLINE:      drawTracks("Offline (SD)"); break;
        case ScreenId::SEARCH:       drawSearch(); break;
        case ScreenId::NOW_PLAYING:  drawNowPlaying(); break;
        case ScreenId::WIFI_LIST:    drawWifiList(); break;
        case ScreenId::WIFI_PASS:    drawWifiPass(); break;
        case ScreenId::SYNC_CATALOG: drawSyncScreen(); break;
        case ScreenId::ABOUT:        drawAbout(); break;
    }

    if (_toastMsg.length() > 0) {
        drawToastOverlay();
    }
}

void UIManager::drawHome() {
    drawHeader("Classicals.de");
    auto& d = M5Cardputer.Display;
    d.setFont(&fonts::Font2);

    const int visible = 5;
    const int rowH = 19;
    int top = max(0, _homeCursor - visible + 1);
    for (int i = 0; i < visible && (top + i) < kHomeCount; ++i) {
        int idx = top + i;
        int y = HEADER_H + 3 + i * rowH;
        bool sel = (idx == _homeCursor);
        uint16_t bg = sel ? COL_SEL_BG : COL_BG;
        if (sel) d.fillRect(3, y, SCREEN_W - 6, rowH - 1, COL_SEL_BG);
        d.setTextColor(sel ? COL_GOLD : COL_TEXT, bg);
        d.setCursor(8, y + 1);
        d.print(sel ? "> " : "  ");
        d.print(kHomeItems[idx]);
    }

    char foot[48];
    snprintf(foot, sizeof(foot), "%u comp | %u trk | ;/. Nav  ENT:Open",
        static_cast<unsigned>(_catalog.getComposerCount()),
        static_cast<unsigned>(_catalog.getTotalTrackCount()));
    drawFooter(foot);
}

void UIManager::drawComposers() {
    drawHeader("Composers");
    auto& d = M5Cardputer.Display;

    const auto& comps = _catalog.getComposers();
    int n = static_cast<int>(comps.size());
    const int visible = 5;
    const int rowH = 19;
    int top = max(0, _composerCursor - visible / 2);
    if (top + visible > n) top = max(0, n - visible);

    for (int i = 0; i < visible && (top + i) < n; ++i) {
        int idx = top + i;
        int y = HEADER_H + 3 + i * rowH;
        bool sel = (idx == _composerCursor);
        uint16_t bg = sel ? COL_SEL_BG : COL_BG;
        if (sel) d.fillRect(3, y, SCREEN_W - 6, rowH - 1, COL_SEL_BG);

        d.setFont(&fonts::Font2);
        if (sel) {
            drawScrollingText(String(comps[idx].name), 7, y + 1, SCREEN_W - 44, COL_GOLD, bg);
        } else {
            d.setTextColor(COL_TEXT, bg);
            d.setCursor(7, y + 1);
            d.print(fitTextToWidth(String(comps[idx].name), SCREEN_W - 44));
        }

        d.setFont(&fonts::DejaVu12);
        d.setTextColor(COL_MUTED, bg);
        d.setCursor(SCREEN_W - 32, y + 4);
        d.printf("%3u", comps[idx].trackCount);
    }

    drawFooter("A-Z:Jump  ;/.:Move  ENT:Open  ESC:Back");
}

void UIManager::drawTracks(const char* headerTitle) {
    drawHeader(headerTitle);
    auto& d = M5Cardputer.Display;

    int n = static_cast<int>(_activeTracks.size());
    if (n == 0) {
        d.setFont(&fonts::Font2);
        d.setTextColor(COL_MUTED, COL_BG);
        d.setCursor(16, 56);
        d.print("No recordings found.");
        drawFooter("ESC/DEL: Back");
        return;
    }

    const int visible = 5;
    const int rowH = 19;
    int top = max(0, _trackCursor - visible / 2);
    if (top + visible > n) top = max(0, n - visible);

    for (int i = 0; i < visible && (top + i) < n; ++i) {
        int idx = top + i;
        int y = HEADER_H + 3 + i * rowH;
        bool sel = (idx == _trackCursor);
        uint16_t bg = sel ? COL_SEL_BG : COL_BG;
        const TrackItem& t = _activeTracks[idx];
        bool cached = t.isOfflineOnly || t.localPath[0] != '\0';

        if (sel) d.fillRect(3, y, SCREEN_W - 6, rowH - 1, COL_SEL_BG);

        int maxW = cached ? (SCREEN_W - 42) : (SCREEN_W - 14);
        d.setFont(&fonts::Font2);
        if (sel) {
            drawScrollingText(String(t.title), 7, y + 1, maxW, COL_GOLD, bg);
        } else {
            d.setTextColor(COL_TEXT, bg);
            d.setCursor(7, y + 1);
            d.print(fitTextToWidth(String(t.title), maxW));
        }

        if (cached) {
            d.setFont(&fonts::Font0);
            d.setTextColor(COL_GREEN, bg);
            d.setCursor(SCREEN_W - 30, y + 6);
            d.print("[SD]");
        }
    }

    drawFooter(";/.:Move  ENT:Play  ESC/DEL:Back");
}

void UIManager::drawSearch() {
    drawHeader("Search Catalog");
    auto& d = M5Cardputer.Display;
    d.setFont(&fonts::DejaVu12);
    d.setTextColor(COL_MUTED, COL_BG);
    d.setCursor(10, 32);
    d.print("Composer, work, or title:");

    d.drawRect(8, 52, SCREEN_W - 16, 28, COL_GOLD);
    d.fillRect(9, 53, SCREEN_W - 18, 26, COL_PANEL);
    d.setFont(&fonts::Font2);
    d.setTextColor(COL_TEXT, COL_PANEL);
    d.setCursor(14, 58);
    d.print(fitTextToWidth(_searchQuery + "_", SCREEN_W - 28));

    drawFooter("Type query  ENT:Search  ESC:Back");
}

void UIManager::drawNowPlaying() {
    drawHeader("Now Playing");
    auto& d = M5Cardputer.Display;
    PlayerStatus st = _audio.getStatus();

    if (_playQueue.empty() || _playQueueIdx >= _playQueue.size()) {
        d.setFont(&fonts::Font2);
        d.setTextColor(COL_MUTED, COL_BG);
        d.setCursor(24, 56);
        d.print("No track selected yet.");
        drawFooter("ESC: Home");
        return;
    }

    const TrackItem& t = _playQueue[_playQueueIdx];

    // Composer (DejaVu12 Gold)
    d.setFont(&fonts::DejaVu12);
    d.setTextColor(COL_GOLD, COL_BG);
    d.setCursor(8, 26);
    d.print(fitTextToWidth(String(t.composer), SCREEN_W - 16));

    // Track Title (Font2 Ivory, auto-scrolling if long)
    d.setFont(&fonts::Font2);
    drawScrollingText(String(t.title), 8, 42, SCREEN_W - 16, COL_TEXT, COL_BG);

    // State + badges line (DejaVu12)
    d.setFont(&fonts::DejaVu12);
    const char* stStr = "STOPPED";
    uint16_t stCol = COL_MUTED;
    switch (st.state) {
        case PlaybackState::BUFFERING:   stStr = "BUFFERING..."; stCol = COL_GOLD; break;
        case PlaybackState::PLAYING:     stStr = "PLAYING";      stCol = COL_GREEN; break;
        case PlaybackState::PAUSED:      stStr = "PAUSED";       stCol = COL_GOLD; break;
        case PlaybackState::DOWNLOADING: stStr = "SAVING...";    stCol = COL_GOLD; break;
        case PlaybackState::ERROR:       stStr = st.errorMsg[0] ? st.errorMsg : "ERROR"; stCol = COL_RED; break;
        default: break;
    }
    d.setTextColor(stCol, COL_BG);
    d.setCursor(8, 63);
    d.print(fitTextToWidth(String(stStr), 135));

    d.setFont(&fonts::Font0);
    d.setTextColor(st.isOffline ? COL_GREEN : COL_GOLD_DIM, COL_BG);
    d.setCursor(150, 66);
    d.print(st.isOffline ? "[SD]" : "[NET]");

    if (_config.getShuffle()) {
        d.setTextColor(COL_GOLD, COL_BG);
        d.setCursor(184, 66);
        d.print("[SHF]");
    }

    // Progress bar (8px tall)
    int barX = 8, barY = 81, barW = SCREEN_W - 16, barH = 8;
    d.drawRect(barX, barY, barW, barH, COL_GOLD_DIM);
    float ratio = 0.0f;
    if (st.bytesTotal > 0) {
        ratio = static_cast<float>(st.bytesRead) / static_cast<float>(st.bytesTotal);
    } else if (st.totalSec > 0) {
        ratio = static_cast<float>(st.elapsedSec) / static_cast<float>(st.totalSec);
    }
    if (ratio > 1.0f) ratio = 1.0f;
    int fillW = static_cast<int>(ratio * (barW - 2));
    if (fillW > 0) d.fillRect(barX + 1, barY + 1, fillW, barH - 2, COL_GOLD);

    // Big, legible Time & Volume (Font2)
    d.setFont(&fonts::Font2);
    d.setTextColor(COL_TEXT, COL_BG);
    d.setCursor(8, 95);
    d.print(formatTime(st.elapsedSec));
    if (st.totalSec > 0) {
        d.setTextColor(COL_MUTED, COL_BG);
        d.print("/");
        d.print(formatTime(st.totalSec));
    }

    int volPct = (static_cast<int>(st.volume) * 100) / 255;
    d.setTextColor(COL_GOLD, COL_BG);
    d.setCursor(156, 95);
    d.printf("VOL %3d%%", volPct);

    drawFooter("SPC:Play ,/.:Trk +/-:Vol D:SD S:Shf");
}

void UIManager::drawWifiList() {
    drawHeader("Select Wi-Fi");
    auto& d = M5Cardputer.Display;

    int n = static_cast<int>(_wifiList.size());
    if (n == 0) {
        d.setFont(&fonts::Font2);
        d.setTextColor(COL_MUTED, COL_BG);
        d.setCursor(14, 56);
        d.print("No 2.4 GHz networks.");
        drawFooter("R:Rescan  ESC:Back");
        return;
    }

    const int visible = 5;
    const int rowH = 19;
    int top = max(0, _wifiCursor - visible / 2);
    if (top + visible > n) top = max(0, n - visible);

    for (int i = 0; i < visible && (top + i) < n; ++i) {
        int idx = top + i;
        int y = HEADER_H + 3 + i * rowH;
        bool sel = (idx == _wifiCursor);
        uint16_t bg = sel ? COL_SEL_BG : COL_BG;
        if (sel) d.fillRect(3, y, SCREEN_W - 6, rowH - 1, COL_SEL_BG);

        d.setFont(&fonts::Font2);
        d.setTextColor(sel ? COL_GOLD : COL_TEXT, bg);
        d.setCursor(7, y + 1);
        d.print(fitTextToWidth(_wifiList[idx].ssid, SCREEN_W - 58));

        d.setFont(&fonts::Font0);
        d.setTextColor(COL_MUTED, bg);
        d.setCursor(SCREEN_W - 44, y + 6);
        d.printf("%ddBm", static_cast<int>(_wifiList[idx].rssi));
    }

    drawFooter(";/.:Move  ENT:Select  R:Rescan  ESC:Back");
}

void UIManager::drawWifiPass() {
    drawHeader("Wi-Fi Password");
    auto& d = M5Cardputer.Display;
    d.setFont(&fonts::DejaVu12);
    d.setTextColor(COL_GOLD, COL_BG);
    d.setCursor(10, 32);
    d.print(fitTextToWidth("SSID: " + _selectedSsid, SCREEN_W - 20));

    d.drawRect(8, 52, SCREEN_W - 16, 28, COL_GOLD);
    d.fillRect(9, 53, SCREEN_W - 18, 26, COL_PANEL);
    d.setFont(&fonts::Font2);
    d.setTextColor(COL_TEXT, COL_PANEL);
    d.setCursor(14, 58);
    String masked;
    for (size_t i = 0; i < _wifiPassInput.length(); ++i) masked += '*';
    d.print(fitTextToWidth(masked + "_", SCREEN_W - 28));

    drawFooter("Type password  ENT:Connect  ESC:Back");
}

void UIManager::drawSyncScreen() {
    drawHeader("Sync Catalog");
    auto& d = M5Cardputer.Display;
    d.setFont(&fonts::Font2);
    d.setTextColor(COL_TEXT, COL_BG);
    d.setCursor(12, 42);
    d.print("Fetching catalog.tsv...");
    drawFooter("Please wait...");
}

void UIManager::drawAbout() {
    drawHeader("About & License");
    auto& d = M5Cardputer.Display;
    d.setFont(&fonts::Font2);
    d.setTextColor(COL_GOLD, COL_BG);
    d.setCursor(8, 26);
    d.printf("Classicals.de v%s", APP_VERSION);

    d.setFont(&fonts::DejaVu12);
    d.setTextColor(COL_TEXT, COL_BG);
    d.setCursor(8, 46);
    d.print("Audio: classicals.de (G. Quendel)");
    d.setCursor(8, 62);
    d.print("License: CC BY-NC 4.0");

    d.setTextColor(COL_MUTED, COL_BG);
    d.setCursor(8, 80);
    d.printf("Catalog: %s (%u trk)",
        _catalog.isUsingSD() ? "SD" : "Built-in",
        static_cast<unsigned>(_catalog.getTotalTrackCount()));
    d.setCursor(8, 96);
    d.printf("Free RAM: %lu KB", static_cast<unsigned long>(ESP.getFreeHeap() / 1024));

    drawFooter("ESC / ENT: Back");
}

void UIManager::drawToastOverlay() {
    auto& d = M5Cardputer.Display;
    int boxW = SCREEN_W - 20;
    d.fillRoundRect(10, SCREEN_H - 40, boxW, 22, 4, COL_PANEL);
    d.drawRoundRect(10, SCREEN_H - 40, boxW, 22, 4, _toastColor);
    d.setFont(&fonts::DejaVu12);
    d.setTextColor(_toastColor, COL_PANEL);
    d.setCursor(16, SCREEN_H - 35);
    d.print(fitTextToWidth(_toastMsg, boxW - 12));
}
