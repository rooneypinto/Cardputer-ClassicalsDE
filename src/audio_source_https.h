#pragma once

#include <Arduino.h>
#include <AudioFileSource.h>
#include <WiFiClientSecure.h>

// Lightweight HTTPS AudioFileSource for ESP32-S3 (no PSRAM required).
// Supports HTTP/1.1 GET over TLS, 301/302 redirects, Content-Length, and
// chunked transfer encoding with minimal heap footprint.
class AudioFileSourceHTTPS : public AudioFileSource {
public:
    AudioFileSourceHTTPS();
    ~AudioFileSourceHTTPS() override;

    bool open(const char* url) override;
    uint32_t read(void* data, uint32_t len) override;
    uint32_t readNonBlock(void* data, uint32_t len) override;
    bool seek(int32_t pos, int dir) override;
    bool close() override;
    bool isOpen() override;
    uint32_t getSize() override;
    uint32_t getPos() override;

    int getLastHttpCode() const { return _httpCode; }

private:
    bool openInternal(const String& url, int redirectsLeft);
    bool parseUrl(const String& url, bool& isHttps, String& host, uint16_t& port, String& path);
    uint32_t readChunked(uint8_t* dst, uint32_t len);
    bool readLine(String& out, uint32_t timeoutMs);

    WiFiClientSecure* _tlsClient = nullptr;
    WiFiClient* _plainClient = nullptr;
    Client* _client = nullptr;

    uint32_t _pos = 0;
    uint32_t _size = 0;
    bool _isChunked = false;
    uint32_t _chunkRemaining = 0;
    bool _eof = false;
    int _httpCode = 0;
};
