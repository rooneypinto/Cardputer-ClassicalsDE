#pragma once

#include <Arduino.h>
#include <M5Cardputer.h>
#include <vector>

#include "app_types.h"
#include "audio_engine.h"
#include "catalog_manager.h"
#include "config_manager.h"

enum class ScreenId : uint8_t {
    HOME = 0,
    COMPOSERS,
    TRACKS,
    SEARCH,
    OFFLINE,
    NOW_PLAYING,
    WIFI_LIST,
    WIFI_PASS,
    SYNC_CATALOG,
    ABOUT,
};

class UIManager {
public:
    UIManager(ConfigManager& config, CatalogManager& catalog, AudioEngine& audio);

    void begin();
    void update();
    void showToast(const String& msg, uint16_t color = 0xFEA0, uint32_t durationMs = 2000);

private:
    void handleKeyboard();
    void wakeScreen();
    void checkScreenDimmer();
    void checkTrackAutoAdvance();

    // Navigation & playback helpers
    void openScreen(ScreenId next);
    void playTrackFromQueue(size_t idx);
    void playNextTrack();
    void playPrevTrack();
    void downloadCurrentTrack();
    void runCatalogSync();
    void startWifiScan();

    // Drawing routines (direct draw, zero full-screen sprite to save 64 KB SRAM)
    void render();
    void drawHeader(const char* title);
    void drawFooter(const char* hint);
    void drawHome();
    void drawComposers();
    void drawTracks(const char* headerTitle);
    void drawSearch();
    void drawNowPlaying();
    void drawWifiList();
    void drawWifiPass();
    void drawSyncScreen();
    void drawAbout();
    void drawToastOverlay();

    static String formatTime(uint32_t sec);
    String fitTextToWidth(const String& s, int maxPx);
    void drawScrollingText(const String& s, int x, int y, int maxPx, uint16_t fg, uint16_t bg);

    ConfigManager& _config;
    CatalogManager& _catalog;
    AudioEngine& _audio;
    M5Canvas _canvas{&M5Cardputer.Display};

    ScreenId _screen = ScreenId::HOME;
    ScreenId _prevTrackSource = ScreenId::COMPOSERS;
    bool _dirty = true;
    bool _needsMarquee = false;
    uint32_t _lastRenderMs = 0;
    uint32_t _lastActivityMs = 0;
    uint32_t _marqueeStartMs = 0;
    bool _screenDimmed = false;

    // Menu & list cursors
    int _homeCursor = 0;
    int _composerCursor = 0;
    int _trackCursor = 0;
    int _wifiCursor = 0;

    // Active lists
    std::vector<TrackItem> _activeTracks;
    std::vector<TrackItem> _playQueue;
    size_t _playQueueIdx = 0;
    int _selectedComposerIdx = -1;

    // Search & Wi-Fi input
    String _searchQuery;
    std::vector<WifiNetwork> _wifiList;
    String _selectedSsid;
    String _wifiPassInput;

    // Toast notification
    String _toastMsg;
    uint16_t _toastColor = 0xFEA0;
    uint32_t _toastUntilMs = 0;
};
