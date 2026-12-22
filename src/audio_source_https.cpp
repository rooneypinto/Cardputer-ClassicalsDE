#include "audio_source_https.h"

AudioFileSourceHTTPS::AudioFileSourceHTTPS() = default;

AudioFileSourceHTTPS::~AudioFileSourceHTTPS() {
    close();
}

bool AudioFileSourceHTTPS::parseUrl(const String& url, bool& isHttps, String& host, uint16_t& port, String& path) {
    String work = url;
    if (work.startsWith("https://")) {
        isHttps = true;
        port = 443;
        work.remove(0, 8);
    } else if (work.startsWith("http://")) {
        isHttps = false;
        port = 80;
        work.remove(0, 7);
    } else {
        return false;
    }

    int slashIdx = work.indexOf('/');
    String hostPort;
    if (slashIdx < 0) {
        hostPort = work;
        path = "/";
    } else {
        hostPort = work.substring(0, slashIdx);
        path = work.substring(slashIdx);
    }

    int colonIdx = hostPort.indexOf(':');
    if (colonIdx > 0) {
        host = hostPort.substring(0, colonIdx);
        port = static_cast<uint16_t>(hostPort.substring(colonIdx + 1).toInt());
    } else {
        host = hostPort;
    }
    return host.length() > 0;
}

bool AudioFileSourceHTTPS::readLine(String& out, uint32_t timeoutMs) {
    out = "";
    uint32_t start = millis();
    while (millis() - start < timeoutMs) {
        if (!_client) return false;
        if (_client->available()) {
            int c = _client->read();
            if (c < 0) continue;
            if (c == '\n') {
                if (out.endsWith("\r")) {
                    out.remove(out.length() - 1);
                }
                return true;
            }
            if (out.length() < 512) {
                out += static_cast<char>(c);
            }
        } else {
            if (!_client->connected()) {
                return out.length() > 0;
            }
            delay(2);
        }
    }
    return false;
}

bool AudioFileSourceHTTPS::open(const char* url) {
    close();
    if (!url || !url[0]) return false;
    return openInternal(String(url), 4);
}

bool AudioFileSourceHTTPS::openInternal(const String& url, int redirectsLeft) {
    bool isHttps = true;
    String host, path;
    uint16_t port = 443;
    if (!parseUrl(url, isHttps, host, port, path)) {
        return false;
    }

    if (isHttps) {
        _tlsClient = new WiFiClientSecure();
        if (!_tlsClient) return false;
        _tlsClient->setInsecure();
        _tlsClient->setTimeout(10);
        _client = _tlsClient;
    } else {
        _plainClient = new WiFiClient();
        if (!_plainClient) return false;
        _plainClient->setTimeout(10);
        _client = _plainClient;
    }

    if (!_client->connect(host.c_str(), port)) {
        close();
        return false;
    }

    String req;
    req.reserve(path.length() + host.length() + 140);
    req += "GET ";
    req += path;
    req += " HTTP/1.1\r\nHost: ";
    req += host;
    req += "\r\nUser-Agent: Cardputer-ClassicalsDE/";
    req += APP_VERSION;
    req += "\r\nAccept: audio/mpeg, */*\r\nConnection: close\r\n\r\n";

    _client->print(req);

    String statusLine;
    if (!readLine(statusLine, 8000)) {
        close();
        return false;
    }

    int sp1 = statusLine.indexOf(' ');
    int sp2 = (sp1 > 0) ? statusLine.indexOf(' ', sp1 + 1) : -1;
    if (sp1 < 0) {
        close();
        return false;
    }
    _httpCode = statusLine.substring(sp1 + 1, sp2 > 0 ? sp2 : statusLine.length()).toInt();

    String location;
    _size = 0;
    _isChunked = false;
    _chunkRemaining = 0;
    _pos = 0;
    _eof = false;

    String line;
    while (readLine(line, 5000)) {
        if (line.length() == 0) {
            break; // End of HTTP headers
        }
        int colon = line.indexOf(':');
        if (colon <= 0) continue;
        String key = line.substring(0, colon);
        key.toLowerCase();
        String val = line.substring(colon + 1);
        val.trim();

        if (key == "content-length") {
            _size = static_cast<uint32_t>(strtoul(val.c_str(), nullptr, 10));
        } else if (key == "transfer-encoding") {
            val.toLowerCase();
            if (val.indexOf("chunked") >= 0) {
                _isChunked = true;
            }
        } else if (key == "location") {
            location = val;
        }
    }

    if ((_httpCode == 301 || _httpCode == 302 || _httpCode == 303 || _httpCode == 307 || _httpCode == 308)
        && location.length() > 0 && redirectsLeft > 0) {
        close();
        if (location.startsWith("/")) {
            location = String(isHttps ? "https://" : "http://") + host + location;
        }
        return openInternal(location, redirectsLeft - 1);
    }

    if (_httpCode < 200 || _httpCode >= 300) {
        close();
        return false;
    }

    return true;
}

uint32_t AudioFileSourceHTTPS::readChunked(uint8_t* dst, uint32_t len) {
    if (_eof || !_client) return 0;

    if (_chunkRemaining == 0) {
        String sizeLine;
        if (!readLine(sizeLine, 5000)) {
            _eof = true;
            return 0;
        }
        int semi = sizeLine.indexOf(';');
        if (semi >= 0) sizeLine = sizeLine.substring(0, semi);
        sizeLine.trim();
        _chunkRemaining = static_cast<uint32_t>(strtoul(sizeLine.c_str(), nullptr, 16));
        if (_chunkRemaining == 0) {
            _eof = true;
            return 0;
        }
    }

    uint32_t toRead = min(len, _chunkRemaining);
    int n = _client->read(dst, toRead);
    if (n > 0) {
        _chunkRemaining -= static_cast<uint32_t>(n);
        _pos += static_cast<uint32_t>(n);
        if (_chunkRemaining == 0) {
            String crlf;
            readLine(crlf, 2000); // consume trailing CRLF
        }
        return static_cast<uint32_t>(n);
    }
    return 0;
}

uint32_t AudioFileSourceHTTPS::read(void* data, uint32_t len) {
    if (!_client || _eof || len == 0) return 0;

    uint8_t* dst = static_cast<uint8_t*>(data);
    uint32_t total = 0;
    uint32_t waitStart = millis();

    while (total < len) {
        if (_size > 0 && _pos >= _size) {
            _eof = true;
            break;
        }
        int avail = _client->available();
        if (avail > 0) {
            uint32_t want = len - total;
            if (_size > 0) {
                want = min(want, _size - _pos);
            }
            uint32_t got = 0;
            if (_isChunked) {
                got = readChunked(dst + total, want);
            } else {
                int r = _client->read(dst + total, want);
                if (r > 0) {
                    got = static_cast<uint32_t>(r);
                    _pos += got;
                }
            }
            if (got > 0) {
                total += got;
                waitStart = millis();
                if (total >= len) break;
            }
        } else {
            if (!_client->connected()) {
                _eof = true;
                break;
            }
            if (millis() - waitStart > 6000) {
                break;
            }
            delay(2);
        }
    }
    return total;
}

uint32_t AudioFileSourceHTTPS::readNonBlock(void* data, uint32_t len) {
    if (!_client || _eof || len == 0) return 0;
    int avail = _client->available();
    if (avail <= 0) {
        if (!_client->connected()) _eof = true;
        return 0;
    }
    uint32_t want = min(len, static_cast<uint32_t>(avail));
    if (_isChunked) {
        return readChunked(static_cast<uint8_t*>(data), want);
    }
    if (_size > 0) {
        want = min(want, _size - _pos);
    }
    int r = _client->read(static_cast<uint8_t*>(data), want);
    if (r > 0) {
        _pos += static_cast<uint32_t>(r);
        return static_cast<uint32_t>(r);
    }
    return 0;
}

bool AudioFileSourceHTTPS::seek(int32_t pos, int dir) {
    (void)pos;
    (void)dir;
    return false;
}

bool AudioFileSourceHTTPS::close() {
    if (_client) {
        _client->stop();
        _client = nullptr;
    }
    if (_tlsClient) {
        delete _tlsClient;
        _tlsClient = nullptr;
    }
    if (_plainClient) {
        delete _plainClient;
        _plainClient = nullptr;
    }
    _eof = true;
    return true;
}

bool AudioFileSourceHTTPS::isOpen() {
    return _client != nullptr && !_eof;
}

uint32_t AudioFileSourceHTTPS::getSize() {
    return _size;
}

uint32_t AudioFileSourceHTTPS::getPos() {
    return _pos;
}
