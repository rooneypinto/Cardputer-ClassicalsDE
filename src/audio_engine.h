#pragma once

#include <Arduino.h>
#include <functional>

enum class PlaybackState : uint8_t {
    STOPPED = 0,
    BUFFERING,
    PLAYING,
    PAUSED,
    DOWNLOADING,
    ERROR,
};

struct PlayerStatus {
    PlaybackState state = PlaybackState::STOPPED;
    bool isOffline = false;
    uint32_t elapsedSec = 0;
    uint32_t totalSec = 0;
    uint32_t bytesRead = 0;
    uint32_t bytesTotal = 0;
    uint8_t volume = 128;
    bool trackFinished = false;
    char errorMsg[64] = {0};
};

class AudioEngine {
public:
    AudioEngine();
    ~AudioEngine();

    bool begin(uint8_t initialVolume = 128);

    // Start streaming from HTTPS URL or playing from microSD path
    bool playUrl(const String& url, uint32_t expectedDurationSec);
    bool playFile(const String& sdPath, uint32_t expectedDurationSec);

    void togglePause();
    void stop();

    void setVolume(uint8_t vol);
    uint8_t getVolume() const { return _volume; }
    void adjustVolume(int delta);

    // Downloads an HTTPS MP3 file to microSD (stops active playback first to free SRAM)
    bool downloadToSD(
        const String& url,
        const String& destPath,
        const std::function<void(uint32_t done, uint32_t total)>& onProgress = nullptr
    );

    PlayerStatus getStatus();
    void clearTrackFinishedFlag();

private:
    enum class CmdType : uint8_t {
        NONE = 0,
        PLAY_URL,
        PLAY_FILE,
        PAUSE_TOGGLE,
        STOP,
    };

    static void audioTaskEntry(void* arg);
    void audioTaskLoop();
    void cleanupPipeline();
    bool startPipelineUrl(const String& url, uint32_t durationSec);
    bool startPipelineFile(const String& path, uint32_t durationSec);

    TaskHandle_t _taskHandle = nullptr;
    SemaphoreHandle_t _mutex = nullptr;

    // Pending command (protected by _mutex)
    CmdType _pendingCmd = CmdType::NONE;
    String _pendingTarget;
    uint32_t _pendingDuration = 0;

    // Live status (protected by _mutex)
    PlayerStatus _status;
    uint8_t _volume = 128;
    uint32_t _playStartMs = 0;
    uint32_t _pausedAccumMs = 0;
    uint32_t _pauseBeginMs = 0;

    // Audio pipeline objects (owned strictly by audioTask)
    class AudioFileSource* _src = nullptr;
    class AudioFileSourceBuffer* _buf = nullptr;
    class AudioGeneratorMP3* _mp3 = nullptr;
    class AudioOutputM5Speaker* _out = nullptr;
};
