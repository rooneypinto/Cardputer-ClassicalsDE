#include "config_manager.h"

#include <Preferences.h>
#include <SD.h>
#include <WiFi.h>

#include "app_types.h"

static constexpr const char* kPrefsNs = "classicals";

bool ConfigManager::begin(bool sdMounted) {
    Preferences prefs;
    if (prefs.begin(kPrefsNs, true)) {
        _ssid = prefs.getString("ssid", "");
        _password = prefs.getString("pass", "");
        _volume = prefs.getUChar("vol", 140);
        _shuffle = prefs.getBool("shuf", false);
        _catalogUrl = prefs.getString("cat_url", DEFAULT_CATALOG_URL);
        prefs.end();
    } else {
        _catalogUrl = DEFAULT_CATALOG_URL;
    }

    if (sdMounted) {
        importFromSD();
    }
    return true;
}

String ConfigManager::extractJsonField(const String& json, const char* key) {
    String pattern = String("\"") + key + "\"";
    int kIdx = json.indexOf(pattern);
    if (kIdx < 0) return "";
    int colon = json.indexOf(':', kIdx + pattern.length());
    if (colon < 0) return "";
    int q1 = json.indexOf('"', colon + 1);
    if (q1 < 0) return "";
    int q2 = json.indexOf('"', q1 + 1);
    if (q2 < 0) return "";
    return json.substring(q1 + 1, q2);
}

bool ConfigManager::importFromSD() {
    // Option 1: /wifi.txt (Line 1 = SSID, Line 2 = Password, optional Line 3 = catalog_url)
    if (SD.exists(SD_WIFI_TXT)) {
        File f = SD.open(SD_WIFI_TXT, FILE_READ);
        if (f) {
            String s = f.readStringUntil('\n');
            String p = f.readStringUntil('\n');
            String u = f.readStringUntil('\n');
            f.close();
            s.trim();
            p.trim();
            u.trim();
            if (s.length() > 0) {
                saveWifiCredentials(s, p);
                if (u.startsWith("http://") || u.startsWith("https://")) {
                    saveCatalogUrl(u);
                }
                return true;
            }
        }
    }

    // Option 2: /wifi.json ({"ssid":"...", "password":"...", "catalog_url":"..."})
    if (SD.exists(SD_WIFI_JSON)) {
        File f = SD.open(SD_WIFI_JSON, FILE_READ);
        if (f) {
            String content = f.readString();
            f.close();
            String s = extractJsonField(content, "ssid");
            String p = extractJsonField(content, "password");
            String u = extractJsonField(content, "catalog_url");
            if (s.length() > 0) {
                saveWifiCredentials(s, p);
                if (u.startsWith("http://") || u.startsWith("https://")) {
                    saveCatalogUrl(u);
                }
                return true;
            }
        }
    }
    return false;
}

void ConfigManager::saveWifiCredentials(const String& ssid, const String& password) {
    _ssid = ssid;
    _password = password;
    Preferences prefs;
    if (prefs.begin(kPrefsNs, false)) {
        prefs.putString("ssid", _ssid);
        prefs.putString("pass", _password);
        prefs.end();
    }
}

void ConfigManager::saveVolume(uint8_t vol) {
    _volume = vol;
    Preferences prefs;
    if (prefs.begin(kPrefsNs, false)) {
        prefs.putUChar("vol", _volume);
        prefs.end();
    }
}

void ConfigManager::saveShuffle(bool shuffle) {
    _shuffle = shuffle;
    Preferences prefs;
    if (prefs.begin(kPrefsNs, false)) {
        prefs.putBool("shuf", _shuffle);
        prefs.end();
    }
}

void ConfigManager::saveCatalogUrl(const String& url) {
    _catalogUrl = url;
    Preferences prefs;
    if (prefs.begin(kPrefsNs, false)) {
        prefs.putString("cat_url", _catalogUrl);
        prefs.end();
    }
}

bool ConfigManager::connectWifi(uint32_t timeoutMs) {
    if (_ssid.length() == 0) return false;
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false); // Prevent Wi-Fi power-save jitter during audio streaming
    WiFi.disconnect(false);
    delay(50);
    WiFi.begin(_ssid.c_str(), _password.c_str());

    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - start) < timeoutMs) {
        delay(100);
    }
    return WiFi.status() == WL_CONNECTED;
}

bool ConfigManager::isWifiConnected() const {
    return WiFi.status() == WL_CONNECTED;
}

int32_t ConfigManager::getWifiRssi() const {
    return WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : -100;
}

std::vector<WifiNetwork> ConfigManager::scanNetworks() {
    std::vector<WifiNetwork> result;
    WiFi.mode(WIFI_STA);
    int n = WiFi.scanNetworks(false, false);
    if (n <= 0) return result;

    for (int i = 0; i < n && result.size() < 20; ++i) {
        String ssid = WiFi.SSID(i);
        if (ssid.length() == 0) continue;
        bool duplicate = false;
        for (const auto& existing : result) {
            if (existing.ssid == ssid) {
                duplicate = true;
                break;
            }
        }
        if (duplicate) continue;
        result.push_back({
            ssid,
            WiFi.RSSI(i),
            WiFi.encryptionType(i) != WIFI_AUTH_OPEN
        });
    }
    WiFi.scanDelete();
    return result;
}
