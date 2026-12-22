#include <M5Cardputer.h>
#include <SD.h>
#include <SPI.h>

#include "app_types.h"
#include "audio_engine.h"
#include "catalog_manager.h"
#include "config_manager.h"
#include "ui_manager.h"

static ConfigManager gConfig;
static CatalogManager gCatalog;
static AudioEngine gAudio;
static UIManager gUI(gConfig, gCatalog, gAudio);

static bool initSDCard() {
    SPI.begin(SD_SPI_SCK_PIN, SD_SPI_MISO_PIN, SD_SPI_MOSI_PIN, SD_SPI_CS_PIN);
    if (!SD.begin(SD_SPI_CS_PIN, SPI, 25000000)) {
        return false;
    }
    return SD.cardType() != CARD_NONE;
}

void setup() {
    auto cfg = M5.config();
    cfg.internal_spk = true;
    M5Cardputer.begin(cfg, true);

    Serial.begin(115200);
    M5Cardputer.Display.setRotation(1);
    M5Cardputer.Display.fillScreen(0x1082);
    M5Cardputer.Display.setFont(&fonts::Font2);
    M5Cardputer.Display.setTextColor(0xD566, 0x1082);
    M5Cardputer.Display.setCursor(44, 40);
    M5Cardputer.Display.print("Classicals.de");
    M5Cardputer.Display.setFont(&fonts::DejaVu12);
    M5Cardputer.Display.setTextColor(0x8C52, 0x1082);
    M5Cardputer.Display.setCursor(48, 66);
    M5Cardputer.Display.print("Initializing...");

    bool sdOk = initSDCard();
    gConfig.begin(sdOk);
    gCatalog.begin(sdOk);
    gAudio.begin(gConfig.getVolume());

    if (gConfig.hasWifiCredentials()) {
        M5Cardputer.Display.fillRect(0, 62, 240, 24, 0x1082);
        M5Cardputer.Display.setCursor(42, 66);
        M5Cardputer.Display.print("Connecting Wi-Fi...");
        gConfig.connectWifi(8000);
    }

    gUI.begin();
}

void loop() {
    M5Cardputer.update();
    gUI.update();
    delay(10);
}
