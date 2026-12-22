#pragma once

#include <AudioOutput.h>
#include <M5Unified.h>

// Triple-buffered ESP8266Audio output routed through M5Cardputer.Speaker (ES8311 codec).
class AudioOutputM5Speaker : public AudioOutput {
public:
    explicit AudioOutputM5Speaker(m5::Speaker_Class* m5sound, uint8_t virtual_sound_channel = 0)
        : _m5sound(m5sound), _virtual_ch(virtual_sound_channel) {
        hertz = 44100;
    }

    ~AudioOutputM5Speaker() override = default;

    bool begin() override {
        _tri_index = 0;
        _tri_buffer_index = 0;
        return true;
    }

    bool ConsumeSample(int16_t sample[2]) override {
        if (_tri_buffer_index < kTriBufSize) {
            _tri_buffer[_tri_index][_tri_buffer_index++] = sample[0];
            _tri_buffer[_tri_index][_tri_buffer_index++] = sample[1];
            return true;
        }
        flush();
        return false;
    }

    void flush() override {
        if (_tri_buffer_index > 0) {
            _m5sound->playRaw(
                _tri_buffer[_tri_index],
                _tri_buffer_index,
                hertz,
                true,   // stereo
                1,      // repeat
                _virtual_ch
            );
            _tri_index = (_tri_index < 2) ? (_tri_index + 1) : 0;
            _tri_buffer_index = 0;
        }
    }

    bool stop() override {
        flush();
        _m5sound->stop(_virtual_ch);
        return true;
    }

private:
    m5::Speaker_Class* _m5sound;
    uint8_t _virtual_ch;
    static constexpr size_t kTriBufSize = 640;
    int16_t _tri_buffer[3][kTriBufSize];
    size_t _tri_buffer_index = 0;
    size_t _tri_index = 0;
};
