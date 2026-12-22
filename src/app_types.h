#pragma once

#include <Arduino.h>
#include <stdint.h>

// M5Stack Cardputer-Adv microSD SPI pins
static constexpr int SD_SPI_SCK_PIN  = 40;
static constexpr int SD_SPI_MISO_PIN = 39;
static constexpr int SD_SPI_MOSI_PIN = 14;
static constexpr int SD_SPI_CS_PIN   = 12;

// SD Card paths
static constexpr const char* SD_CATALOG_PATH = "/catalog.tsv";
static constexpr const char* SD_CACHE_DIR    = "/classicals";
static constexpr const char* SD_WIFI_TXT     = "/wifi.txt";
static constexpr const char* SD_WIFI_JSON    = "/wifi.json";

#ifndef APP_VERSION
#define APP_VERSION "1.0.0"
#endif

#ifndef DEFAULT_CATALOG_URL
#define DEFAULT_CATALOG_URL "https://raw.githubusercontent.com/rooneypinto/Cardputer-ClassicalsDE/main/catalog/catalog.tsv"
#endif

struct ComposerEntry {
    char name[48];
    char dates[16];
    uint32_t fileOffset;   // Byte offset of first 'T' line after 'C' line
    uint16_t trackCount;
    bool fromEmbedded;
};

struct TrackItem {
    char composer[48];
    char work[64];
    char title[64];
    uint16_t durationSec;
    uint8_t serverIdx;
    uint32_t lineOffset;   // Offset in catalog.tsv (or index if embedded)
    bool fromEmbedded;
    bool isOfflineOnly;    // True when browsing /classicals/ directly
    char localPath[96];    // Non-empty if cached on SD or offline file
};
