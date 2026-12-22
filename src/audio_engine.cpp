#include "audio_engine.h"

#include <AudioFileSourceBuffer.h>
#include <AudioFileSourceSD.h>
#include <AudioGeneratorMP3.h>
#include <M5Cardputer.h>
#include <SD.h>

#include "audio_output_m5speaker.h"
#include "audio_source_https.h"

static constexpr size_t kStreamBufferBytes = 8192;
static constexpr uint32_t kAudioTaskStack  = 8192;

AudioEngine::AudioEngine() = default;

AudioEngine::~AudioEngine() {
    stop();
    if (_taskHandle) {
        vTaskDelete(_taskHandle);
        _taskHandle = nullptr;
    }
    if (_mutex) {
        vSemaphoreDelete(_mutex);
        _mutex = nullptr;
    }
}

bool AudioEngine::begin(uint8_t initialVolume) {
    _mutex = xSemaphoreCreateMutex();
    if (!_mutex) return false;

    auto spkCfg = M5Cardputer.Speaker.config();
    spkCfg.sample_rate = 44100;
    spkCfg.task_pinned_core = 1;
    spkCfg.task_priority = 4;
    spkCfg.dma_buf_count = 16;
    spkCfg.dma_buf_len = 256;
    M5Cardputer.Speaker.config(spkCfg);
    M5Cardputer.Speaker.begin();

    setVolume(initialVolume);

    BaseType_t ok = xTaskCreatePinnedToCore(
        audioTaskEntry,
        "AudioEngine",
        kAudioTaskStack,
        this,
        3,
        &_taskHandle,
        0 // Core 0: networking + MP3 decode loop; Core 1: UI + Speaker DMA
    );
    return ok == pdPASS;
}

void AudioEngine::setVolume(uint8_t vol) {
    _volume = vol;
    M5Cardputer.Speaker.setVolume(_volume);
    if (_mutex && xSemaphoreTake(_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        _status.volume = _volume;
        xSemaphoreGive(_mutex);
    }
}

void AudioEngine::adjustVolume(int delta) {
    int v = static_cast<int>(_volume) + delta;
    if (v < 0) v = 0;
    if (v > 255) v = 255;
    setVolume(static_cast<uint8_t>(v));
}

bool AudioEngine::playUrl(const String& url, uint32_t expectedDurationSec) {
    if (!_mutex) return false;
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(200)) != pdTRUE) return false;
    _pendingTarget = url;
    _pendingDuration = expectedDurationSec;
    _pendingCmd = CmdType::PLAY_URL;
    _status.state = PlaybackState::BUFFERING;
    _status.isOffline = false;
    _status.trackFinished = false;
    _status.errorMsg[0] = '\0';
    _status.elapsedSec = 0;
    _status.totalSec = expectedDurationSec;
    xSemaphoreGive(_mutex);
    return true;
}

bool AudioEngine::playFile(const String& sdPath, uint32_t expectedDurationSec) {
    if (!_mutex) return false;
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(200)) != pdTRUE) return false;
    _pendingTarget = sdPath;
    _pendingDuration = expectedDurationSec;
    _pendingCmd = CmdType::PLAY_FILE;
    _status.state = PlaybackState::BUFFERING;
    _status.isOffline = true;
    _status.trackFinished = false;
    _status.errorMsg[0] = '\0';
    _status.elapsedSec = 0;
    _status.totalSec = expectedDurationSec;
    xSemaphoreGive(_mutex);
    return true;
}

void AudioEngine::togglePause() {
    if (!_mutex) return;
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(200)) == pdTRUE) {
        _pendingCmd = CmdType::PAUSE_TOGGLE;
        xSemaphoreGive(_mutex);
    }
}

void AudioEngine::stop() {
    if (!_mutex) return;
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(200)) == pdTRUE) {
        _pendingCmd = CmdType::STOP;
        xSemaphoreGive(_mutex);
    }
    // Give the audio task a brief moment to release TLS/MP3 buffers
    for (int i = 0; i < 40; ++i) {
        PlayerStatus st = getStatus();
        if (st.state == PlaybackState::STOPPED || st.state == PlaybackState::ERROR) {
            break;
        }
        delay(10);
    }
}

PlayerStatus AudioEngine::getStatus() {
    PlayerStatus snap;
    if (_mutex && xSemaphoreTake(_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        snap = _status;
        xSemaphoreGive(_mutex);
    }
    return snap;
}

void AudioEngine::clearTrackFinishedFlag() {
    if (_mutex && xSemaphoreTake(_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        _status.trackFinished = false;
        xSemaphoreGive(_mutex);
    }
}

void AudioEngine::cleanupPipeline() {
    if (_mp3) {
        if (_mp3->isRunning()) _mp3->stop();
        delete _mp3;
        _mp3 = nullptr;
    }
    if (_out) {
        _out->stop();
        delete _out;
        _out = nullptr;
    }
    if (_buf) {
        _buf->close();
        delete _buf;
        _buf = nullptr;
    }
    if (_src) {
        _src->close();
        delete _src;
        _src = nullptr;
    }
}

bool AudioEngine::startPipelineUrl(const String& url, uint32_t durationSec) {
    cleanupPipeline();

    auto* httpsSrc = new AudioFileSourceHTTPS();
    if (!httpsSrc || !httpsSrc->open(url.c_str())) {
        int code = httpsSrc ? httpsSrc->getLastHttpCode() : 0;
        delete httpsSrc;
        if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
            _status.state = PlaybackState::ERROR;
            snprintf(_status.errorMsg, sizeof(_status.errorMsg), "Stream failed (HTTP %d)", code);
            xSemaphoreGive(_mutex);
        }
        return false;
    }

    _src = httpsSrc;
    _buf = new AudioFileSourceBuffer(_src, kStreamBufferBytes);
    _out = new AudioOutputM5Speaker(&M5Cardputer.Speaker, 0);
    _mp3 = new AudioGeneratorMP3();

    if (!_buf || !_out || !_mp3 || !_mp3->begin(_buf, _out)) {
        cleanupPipeline();
        if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
            _status.state = PlaybackState::ERROR;
            snprintf(_status.errorMsg, sizeof(_status.errorMsg), "MP3 decoder init failed");
            xSemaphoreGive(_mutex);
        }
        return false;
    }

    _playStartMs = millis();
    _pausedAccumMs = 0;
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        _status.state = PlaybackState::PLAYING;
        _status.isOffline = false;
        _status.totalSec = durationSec;
        _status.bytesTotal = _src->getSize();
        _status.bytesRead = 0;
        _status.elapsedSec = 0;
        _status.trackFinished = false;
        xSemaphoreGive(_mutex);
    }
    return true;
}

bool AudioEngine::startPipelineFile(const String& path, uint32_t durationSec) {
    cleanupPipeline();

    auto* sdSrc = new AudioFileSourceSD(path.c_str());
    if (!sdSrc || !sdSrc->isOpen()) {
        delete sdSrc;
        if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
            _status.state = PlaybackState::ERROR;
            snprintf(_status.errorMsg, sizeof(_status.errorMsg), "Cannot open SD file");
            xSemaphoreGive(_mutex);
        }
        return false;
    }

    _src = sdSrc;
    _out = new AudioOutputM5Speaker(&M5Cardputer.Speaker, 0);
    _mp3 = new AudioGeneratorMP3();

    if (!_out || !_mp3 || !_mp3->begin(_src, _out)) {
        cleanupPipeline();
        if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
            _status.state = PlaybackState::ERROR;
            snprintf(_status.errorMsg, sizeof(_status.errorMsg), "Local MP3 init failed");
            xSemaphoreGive(_mutex);
        }
        return false;
    }

    _playStartMs = millis();
    _pausedAccumMs = 0;
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        _status.state = PlaybackState::PLAYING;
        _status.isOffline = true;
        _status.totalSec = durationSec;
        _status.bytesTotal = _src->getSize();
        _status.bytesRead = 0;
        _status.elapsedSec = 0;
        _status.trackFinished = false;
        xSemaphoreGive(_mutex);
    }
    return true;
}

void AudioEngine::audioTaskEntry(void* arg) {
    static_cast<AudioEngine*>(arg)->audioTaskLoop();
}

void AudioEngine::audioTaskLoop() {
    uint32_t lastStatUpdateMs = 0;

    while (true) {
        CmdType cmd = CmdType::NONE;
        String target;
        uint32_t dur = 0;

        if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(5)) == pdTRUE) {
            cmd = _pendingCmd;
            if (cmd != CmdType::NONE) {
                target = _pendingTarget;
                dur = _pendingDuration;
                _pendingCmd = CmdType::NONE;
            }
            xSemaphoreGive(_mutex);
        }

        if (cmd == CmdType::STOP) {
            cleanupPipeline();
            if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
                _status.state = PlaybackState::STOPPED;
                _status.elapsedSec = 0;
                xSemaphoreGive(_mutex);
            }
        } else if (cmd == CmdType::PLAY_URL) {
            startPipelineUrl(target, dur);
        } else if (cmd == CmdType::PLAY_FILE) {
            startPipelineFile(target, dur);
        } else if (cmd == CmdType::PAUSE_TOGGLE) {
            if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
                if (_status.state == PlaybackState::PLAYING) {
                    _status.state = PlaybackState::PAUSED;
                    _pauseBeginMs = millis();
                    M5Cardputer.Speaker.stop(0);
                } else if (_status.state == PlaybackState::PAUSED) {
                    _status.state = PlaybackState::PLAYING;
                    _pausedAccumMs += (millis() - _pauseBeginMs);
                }
                xSemaphoreGive(_mutex);
            }
        }

        PlaybackState curState = PlaybackState::STOPPED;
        if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(5)) == pdTRUE) {
            curState = _status.state;
            xSemaphoreGive(_mutex);
        }

        if (curState == PlaybackState::PLAYING && _mp3) {
            if (_mp3->isRunning()) {
                if (!_mp3->loop()) {
                    // Track naturally ended
                    cleanupPipeline();
                    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
                        _status.state = PlaybackState::STOPPED;
                        _status.trackFinished = true;
                        xSemaphoreGive(_mutex);
                    }
                } else {
                    uint32_t now = millis();
                    if (now - lastStatUpdateMs >= 250) {
                        lastStatUpdateMs = now;
                        uint32_t elapsed = (now - _playStartMs - _pausedAccumMs) / 1000;
                        uint32_t pos = _src ? _src->getPos() : 0;
                        uint32_t sz = _src ? _src->getSize() : 0;
                        if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
                            _status.elapsedSec = elapsed;
                            _status.bytesRead = pos;
                            _status.bytesTotal = sz;
                            xSemaphoreGive(_mutex);
                        }
                    }
                }
            }
            vTaskDelay(1);
        } else {
            vTaskDelay(pdMS_TO_TICKS(15));
        }
    }
}

bool AudioEngine::downloadToSD(
    const String& url,
    const String& destPath,
    const std::function<void(uint32_t done, uint32_t total)>& onProgress
) {
    // Free active playback TLS/MP3 memory before opening download TLS connection
    stop();

    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        _status.state = PlaybackState::DOWNLOADING;
        _status.errorMsg[0] = '\0';
        xSemaphoreGive(_mutex);
    }

    AudioFileSourceHTTPS src;
    if (!src.open(url.c_str())) {
        if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
            _status.state = PlaybackState::ERROR;
            snprintf(_status.errorMsg, sizeof(_status.errorMsg), "Download HTTP %d", src.getLastHttpCode());
            xSemaphoreGive(_mutex);
        }
        return false;
    }

    String tmpPath = destPath + ".part";
    File outFile = SD.open(tmpPath.c_str(), FILE_WRITE);
    if (!outFile) {
        src.close();
        if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
            _status.state = PlaybackState::ERROR;
            snprintf(_status.errorMsg, sizeof(_status.errorMsg), "SD write open failed");
            xSemaphoreGive(_mutex);
        }
        return false;
    }

    const uint32_t totalBytes = src.getSize();
    uint8_t buf[2048];
    uint32_t downloaded = 0;
    uint32_t lastCbMs = 0;

    while (src.isOpen()) {
        uint32_t n = src.read(buf, sizeof(buf));
        if (n == 0) break;
        size_t written = outFile.write(buf, n);
        if (written != n) {
            outFile.close();
            SD.remove(tmpPath.c_str());
            src.close();
            if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
                _status.state = PlaybackState::ERROR;
                snprintf(_status.errorMsg, sizeof(_status.errorMsg), "SD write error");
                xSemaphoreGive(_mutex);
            }
            return false;
        }
        downloaded += n;
        uint32_t now = millis();
        if (onProgress && (now - lastCbMs >= 150 || (totalBytes > 0 && downloaded >= totalBytes))) {
            lastCbMs = now;
            onProgress(downloaded, totalBytes);
        }
        yield();
    }

    outFile.close();
    src.close();

    bool ok = (downloaded > 4096) && (totalBytes == 0 || downloaded >= totalBytes);
    if (ok) {
        if (SD.exists(destPath.c_str())) SD.remove(destPath.c_str());
        ok = SD.rename(tmpPath.c_str(), destPath.c_str());
    } else {
        SD.remove(tmpPath.c_str());
    }

    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        _status.state = ok ? PlaybackState::STOPPED : PlaybackState::ERROR;
        if (!ok) snprintf(_status.errorMsg, sizeof(_status.errorMsg), "Incomplete download");
        xSemaphoreGive(_mutex);
    }
    return ok;
}
