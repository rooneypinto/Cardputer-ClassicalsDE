#pragma once

#include <Arduino.h>
#include <vector>

struct WifiNetwork {
    String ssid;
    int32_t rssi;
    bool encrypted;
};

class ConfigManager {
public:
    bool begin(bool sdMounted);

    // Wi-Fi credentials
    bool hasWifiCredentials() const { return _ssid.length() > 0; }
    const String& getSsid() const { return _ssid; }
    const String& getPassword() const { return _password; }
    void saveWifiCredentials(const String& ssid, const String& password);

    // Preferences
    uint8_t getVolume() const { return _volume; }
    void saveVolume(uint8_t vol);

    bool getShuffle() const { return _shuffle; }
    void saveShuffle(bool shuffle);

    const String& getCatalogUrl() const { return _catalogUrl; }
    void saveCatalogUrl(const String& url);

    // Wi-Fi operations
    bool connectWifi(uint32_t timeoutMs = 12000);
    bool isWifiConnected() const;
    int32_t getWifiRssi() const;
    std::vector<WifiNetwork> scanNetworks();

private:
    bool importFromSD();
    String extractJsonField(const String& json, const char* key);

    String _ssid;
    String _password;
    String _catalogUrl;
    uint8_t _volume = 128;
    bool _shuffle = false;
};
