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
    M5Cardputer.Display.setTextColor(0xD566, 0x1082);
    M5Cardputer.Display.setTextSize(1);
    M5Cardputer.Display.setCursor(28, 44);
    M5Cardputer.Display.print("Classicals.de for Cardputer-Adv");
    M5Cardputer.Display.setTextColor(0x8C52, 0x1082);
    M5Cardputer.Display.setCursor(54, 62);
    M5Cardputer.Display.print("Initializing hardware...");

    bool sdOk = initSDCard();
    gConfig.begin(sdOk);
    gCatalog.begin(sdOk);
    gAudio.begin(gConfig.getVolume());

    if (gConfig.hasWifiCredentials()) {
        M5Cardputer.Display.fillRect(0, 58, 240, 20, 0x1082);
        M5Cardputer.Display.setCursor(40, 62);
        M5Cardputer.Display.printf("Connecting Wi-Fi...");
        gConfig.connectWifi(8000);
    }

    gUI.begin();
}

void loop() {
    M5Cardputer.update();
    gUI.update();
    delay(10);
}
