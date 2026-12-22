#include "catalog_manager.h"

#include <SD.h>

#include "audio_source_https.h"

// Built-in fallback catalog (PROGMEM) so the firmware works immediately even without an SD card.
static const char kEmbeddedCatalogTsv[] PROGMEM =
    "#CLASSICALS_TSV\t1\n"
    "#SERVERS\thttps://library3.classicalmusicarchive.org\thttps://library2.classicalmusicarchive.org\thttps://library.classicalmusicarchive.org\n"
    "C\tJohann Sebastian Bach\t1685 - 1750\n"
    "T\tAir on the G String, BWV 1068\tAir on the G String, BWV 1068\t124\t0\t/music/Bach/Air%20on%20the%20G%20String%20-%20BWV%201068/original/Classicals.de%20-%20Bach%20-%20Air%20on%20the%20G%20String%20-%20BWV%201068%20-%20Arranged%20for%20Woodwinds%20and%20Strings.mp3\n"
    "C\tLudwig van Beethoven\t1770 - 1827\n"
    "T\tCoriolan Overture, Op. 62\tCoriolan Overture, Op. 62\t499\t0\t/music/Beethoven/Coriolan%20Overture%2C%20Op.%2062/external/Classicals.de%20-%20Beethoven%20-%20Coriolan%20Overture%20-%20Op.62.mp3\n"
    "C\tJohannes Brahms\t1833 - 1897\n"
    "T\t4 Serious Songs, Op. 121\tI. Andante - Arranged for Piano\t211\t0\t/music/Brahms/4%20Serious%20Songs%2C%20Op.%20121/original/Classicals.de%20-%20Brahms%20-%204%20Serious%20Songs%2C%20Op.%20121%20-%20I.%20Andante%20-%20Arranged%20for%20Piano.mp3\n"
    "C\tFrederic Chopin\t1810 - 1849\n"
    "T\tAllegro de concert, Op. 46\tAllegro de concert in A major, Op. 46\t760\t2\t/music/Chopin/Other%20Works/Allegro%20de%20concert%20in%20A%20major%2C%20Op.%2046/external/Classicals.de%20-%20Chopin%20-%20Allegro%20de%20concert%2C%20Op.%2046.mp3\n"
    "C\tClaude Debussy\t1862 - 1918\n"
    "T\tArabesques, L. 66\tArabesque No. 1, L. 66\t262\t0\t/music/Debussy/Arabesques%2C%20L.%2066/Arabesque%20No.%201/original/Classicals.de%20-%20Debussy%20-%20Arabesque%20No.%201%20-%20L.%2066.mp3\n"
    "C\tAntonin Dvorak\t1841 - 1904\n"
    "T\tHumoresques, Op. 101\tHumoresques, Op. 101, B. 187\t1363\t0\t/music/Dvorak/Humoresques%2C%20Op.%20101/original/Classicals.de%20-%20Dvorak%20-%20Humoresques%20-%20Op.%20101%20B.%20187%20No.%201%20-%208%20(Complete)%20%26%20B.%20138%20-%20Concert%20Grand%20Mix.mp3\n"
    "C\tWolfgang Amadeus Mozart\t1756 - 1791\n"
    "T\tCosi fan tutte, K. 588\tCome scoglio\t346\t0\t/music/Mozart/Cosi%20fan%20tutte%2C%20K.%20588/external/Classicals.de%20-%20Cosi%20Fan%20Tutte%2C%20Come%20Scoglio%20-%20Mozart%2C%20Wolfgang%20Amadeus%20%28MIT%20Symphony%20Orchestra%29.mp3\n";

bool CatalogManager::begin(bool sdMounted) {
    _sdMounted = sdMounted;
    if (_sdMounted && !SD.exists(SD_CACHE_DIR)) {
        SD.mkdir(SD_CACHE_DIR);
    }
    return reload();
}

bool CatalogManager::reload() {
    _composers.clear();
    _servers.clear();
    _totalTracks = 0;

    if (_sdMounted && SD.exists(SD_CATALOG_PATH)) {
        if (indexFromSD()) {
            _usingSD = true;
            return true;
        }
    }

    indexFromEmbedded();
    _usingSD = false;
    return true;
}

void CatalogManager::splitTabs(const String& line, String* parts, size_t maxParts, size_t& outCount) {
    outCount = 0;
    int start = 0;
    int len = line.length();
    while (start <= len && outCount < maxParts) {
        int tab = line.indexOf('\t', start);
        if (tab < 0) {
            parts[outCount++] = line.substring(start);
            break;
        }
        parts[outCount++] = line.substring(start, tab);
        start = tab + 1;
    }
}

bool CatalogManager::indexFromSD() {
    File f = SD.open(SD_CATALOG_PATH, FILE_READ);
    if (!f) return false;

    String parts[8];
    size_t count = 0;
    int currentComposer = -1;

    while (f.available()) {
        String line = f.readStringUntil('\n');
        line.trim();
        if (line.length() == 0) continue;

        if (line.startsWith("#SERVERS\t")) {
            splitTabs(line, parts, 8, count);
            _servers.clear();
            for (size_t i = 1; i < count; ++i) {
                if (parts[i].length() > 0) _servers.push_back(parts[i]);
            }
        } else if (line.startsWith("C\t")) {
            splitTabs(line, parts, 4, count);
            if (count >= 2) {
                ComposerEntry ce{};
                strlcpy(ce.name, parts[1].c_str(), sizeof(ce.name));
                if (count >= 3) strlcpy(ce.dates, parts[2].c_str(), sizeof(ce.dates));
                ce.fileOffset = f.position();
                ce.trackCount = 0;
                ce.fromEmbedded = false;
                _composers.push_back(ce);
                currentComposer = static_cast<int>(_composers.size()) - 1;
            }
        } else if (line.startsWith("T\t") && currentComposer >= 0) {
            _composers[currentComposer].trackCount++;
            _totalTracks++;
        }
    }

    f.close();
    return !_composers.empty() && !_servers.empty();
}

void CatalogManager::indexFromEmbedded() {
    const char* p = kEmbeddedCatalogTsv;
    size_t offset = 0;
    String parts[8];
    size_t count = 0;
    int currentComposer = -1;

    while (p[offset] != '\0') {
        size_t lineStart = offset;
        while (p[offset] != '\0' && p[offset] != '\n') {
            offset++;
        }
        String line = String(p + lineStart).substring(0, offset - lineStart);
        if (p[offset] == '\n') offset++;
        line.trim();
        if (line.length() == 0) continue;

        if (line.startsWith("#SERVERS\t")) {
            splitTabs(line, parts, 8, count);
            _servers.clear();
            for (size_t i = 1; i < count; ++i) {
                if (parts[i].length() > 0) _servers.push_back(parts[i]);
            }
        } else if (line.startsWith("C\t")) {
            splitTabs(line, parts, 4, count);
            if (count >= 2) {
                ComposerEntry ce{};
                strlcpy(ce.name, parts[1].c_str(), sizeof(ce.name));
                if (count >= 3) strlcpy(ce.dates, parts[2].c_str(), sizeof(ce.dates));
                ce.fileOffset = static_cast<uint32_t>(offset);
                ce.trackCount = 0;
                ce.fromEmbedded = true;
                _composers.push_back(ce);
                currentComposer = static_cast<int>(_composers.size()) - 1;
            }
        } else if (line.startsWith("T\t") && currentComposer >= 0) {
            _composers[currentComposer].trackCount++;
            _totalTracks++;
        }
    }
}

void CatalogManager::getTracksForComposer(size_t composerIdx, std::vector<TrackItem>& outTracks) const {
    outTracks.clear();
    if (composerIdx >= _composers.size()) return;

    const ComposerEntry& ce = _composers[composerIdx];
    String parts[7];
    size_t count = 0;

    if (!ce.fromEmbedded && _usingSD) {
        File f = SD.open(SD_CATALOG_PATH, FILE_READ);
        if (!f) return;
        f.seek(ce.fileOffset);

        while (f.available() && outTracks.size() < 120) {
            uint32_t linePos = f.position();
            String line = f.readStringUntil('\n');
            line.trim();
            if (line.startsWith("C\t")) break;
            if (!line.startsWith("T\t")) continue;

            splitTabs(line, parts, 7, count);
            if (count < 6) continue;

            TrackItem t{};
            strlcpy(t.composer, ce.name, sizeof(t.composer));
            strlcpy(t.work, parts[1].c_str(), sizeof(t.work));
            strlcpy(t.title, parts[2].c_str(), sizeof(t.title));
            t.durationSec = static_cast<uint16_t>(parts[3].toInt());
            t.serverIdx = static_cast<uint8_t>(parts[4].toInt());
            t.lineOffset = linePos;
            t.fromEmbedded = false;
            t.isOfflineOnly = false;
            if (_sdMounted) {
                String cp = buildCachePath(t);
                if (SD.exists(cp.c_str())) {
                    strlcpy(t.localPath, cp.c_str(), sizeof(t.localPath));
                }
            }
            outTracks.push_back(t);
        }
        f.close();
    } else {
        const char* p = kEmbeddedCatalogTsv;
        size_t offset = ce.fileOffset;
        while (p[offset] != '\0' && outTracks.size() < 120) {
            uint32_t linePos = static_cast<uint32_t>(offset);
            size_t lineStart = offset;
            while (p[offset] != '\0' && p[offset] != '\n') offset++;
            String line = String(p + lineStart).substring(0, offset - lineStart);
            if (p[offset] == '\n') offset++;
            line.trim();
            if (line.startsWith("C\t")) break;
            if (!line.startsWith("T\t")) continue;

            splitTabs(line, parts, 7, count);
            if (count < 6) continue;

            TrackItem t{};
            strlcpy(t.composer, ce.name, sizeof(t.composer));
            strlcpy(t.work, parts[1].c_str(), sizeof(t.work));
            strlcpy(t.title, parts[2].c_str(), sizeof(t.title));
            t.durationSec = static_cast<uint16_t>(parts[3].toInt());
            t.serverIdx = static_cast<uint8_t>(parts[4].toInt());
            t.lineOffset = linePos;
            t.fromEmbedded = true;
            t.isOfflineOnly = false;
            if (_sdMounted) {
                String cp = buildCachePath(t);
                if (SD.exists(cp.c_str())) {
                    strlcpy(t.localPath, cp.c_str(), sizeof(t.localPath));
                }
            }
            outTracks.push_back(t);
        }
    }
}

void CatalogManager::searchTracks(const String& query, std::vector<TrackItem>& outTracks, size_t maxResults) const {
    outTracks.clear();
    String q = query;
    q.trim();
    q.toLowerCase();
    if (q.length() == 0) return;

    String parts[7];
    size_t count = 0;

    if (_usingSD) {
        File f = SD.open(SD_CATALOG_PATH, FILE_READ);
        if (!f) return;

        String currentComposer;
        String currentComposerLow;

        while (f.available() && outTracks.size() < maxResults) {
            uint32_t linePos = f.position();
            String line = f.readStringUntil('\n');
            line.trim();

            if (line.startsWith("C\t")) {
                splitTabs(line, parts, 4, count);
                if (count >= 2) {
                    currentComposer = parts[1];
                    currentComposerLow = currentComposer;
                    currentComposerLow.toLowerCase();
                }
            } else if (line.startsWith("T\t")) {
                splitTabs(line, parts, 7, count);
                if (count < 6) continue;

                String workLow = parts[1];
                workLow.toLowerCase();
                String titleLow = parts[2];
                titleLow.toLowerCase();

                if (currentComposerLow.indexOf(q) >= 0 || workLow.indexOf(q) >= 0 || titleLow.indexOf(q) >= 0) {
                    TrackItem t{};
                    strlcpy(t.composer, currentComposer.c_str(), sizeof(t.composer));
                    strlcpy(t.work, parts[1].c_str(), sizeof(t.work));
                    strlcpy(t.title, parts[2].c_str(), sizeof(t.title));
                    t.durationSec = static_cast<uint16_t>(parts[3].toInt());
                    t.serverIdx = static_cast<uint8_t>(parts[4].toInt());
                    t.lineOffset = linePos;
                    t.fromEmbedded = false;
                    t.isOfflineOnly = false;
                    if (_sdMounted) {
                        String cp = buildCachePath(t);
                        if (SD.exists(cp.c_str())) {
                            strlcpy(t.localPath, cp.c_str(), sizeof(t.localPath));
                        }
                    }
                    outTracks.push_back(t);
                }
            }
        }
        f.close();
    } else {
        for (size_t i = 0; i < _composers.size() && outTracks.size() < maxResults; ++i) {
            std::vector<TrackItem> compTracks;
            getTracksForComposer(i, compTracks);
            for (const auto& t : compTracks) {
                String hay = String(t.composer) + " " + t.work + " " + t.title;
                hay.toLowerCase();
                if (hay.indexOf(q) >= 0) {
                    outTracks.push_back(t);
                    if (outTracks.size() >= maxResults) break;
                }
            }
        }
    }
}

void CatalogManager::getOfflineTracks(std::vector<TrackItem>& outTracks) const {
    outTracks.clear();
    if (!_sdMounted) return;

    File dir = SD.open(SD_CACHE_DIR);
    if (!dir || !dir.isDirectory()) return;

    while (outTracks.size() < 120) {
        File entry = dir.openNextFile();
        if (!entry) break;
        if (!entry.isDirectory()) {
            String name = String(entry.name());
            String low = name;
            low.toLowerCase();
            if (low.endsWith(".mp3")) {
                TrackItem t{};
                int slash = name.lastIndexOf('/');
                String base = (slash >= 0) ? name.substring(slash + 1) : name;
                String display = base.substring(0, base.length() - 4);
                display.replace('_', ' ');

                strlcpy(t.composer, "Offline (SD)", sizeof(t.composer));
                strlcpy(t.work, "Saved Recording", sizeof(t.work));
                strlcpy(t.title, display.c_str(), sizeof(t.title));
                t.durationSec = 0;
                t.isOfflineOnly = true;

                String fullPath = name.startsWith("/") ? name : (String(SD_CACHE_DIR) + "/" + base);
                strlcpy(t.localPath, fullPath.c_str(), sizeof(t.localPath));
                outTracks.push_back(t);
            }
        }
        entry.close();
    }
    dir.close();
}

String CatalogManager::resolveTrackUrl(const TrackItem& track) const {
    if (track.isOfflineOnly || _servers.empty()) return "";

    String line;
    if (!track.fromEmbedded && _usingSD) {
        File f = SD.open(SD_CATALOG_PATH, FILE_READ);
        if (!f) return "";
        f.seek(track.lineOffset);
        line = f.readStringUntil('\n');
        f.close();
    } else {
        const char* p = kEmbeddedCatalogTsv + track.lineOffset;
        size_t len = 0;
        while (p[len] != '\0' && p[len] != '\n') len++;
        line = String(p).substring(0, len);
    }

    line.trim();
    String parts[7];
    size_t count = 0;
    splitTabs(line, parts, 7, count);
    if (count < 6) return "";

    size_t sIdx = static_cast<size_t>(parts[4].toInt());
    if (sIdx >= _servers.size()) sIdx = 0;
    return _servers[sIdx] + parts[5];
}

uint32_t CatalogManager::fnv1aHash(const String& s) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < s.length(); ++i) {
        h ^= static_cast<uint8_t>(s[i]);
        h *= 16777619u;
    }
    return h;
}

String CatalogManager::sanitizeFilename(const String& s, size_t maxLen) {
    String out;
    out.reserve(maxLen);
    bool lastUnderscore = false;
    for (size_t i = 0; i < s.length() && out.length() < maxLen; ++i) {
        char c = s[i];
        if (isalnum(static_cast<unsigned char>(c)) || c == '-') {
            out += c;
            lastUnderscore = false;
        } else if (!lastUnderscore && out.length() > 0) {
            out += '_';
            lastUnderscore = true;
        }
    }
    while (out.endsWith("_")) out.remove(out.length() - 1);
    return out;
}

String CatalogManager::buildCachePath(const TrackItem& track) const {
    String compShort = sanitizeFilename(String(track.composer), 16);
    String titleShort = sanitizeFilename(String(track.title), 26);
    uint32_t h = fnv1aHash(String(track.composer) + "|" + track.work + "|" + track.title);
    char hex[10];
    snprintf(hex, sizeof(hex), "%06x", static_cast<unsigned>(h & 0xFFFFFF));
    return String(SD_CACHE_DIR) + "/" + compShort + "-" + titleShort + "_" + hex + ".mp3";
}

bool CatalogManager::isTrackCached(const TrackItem& track) const {
    if (!_sdMounted) return false;
    if (track.localPath[0] != '\0') return SD.exists(track.localPath);
    return SD.exists(buildCachePath(track).c_str());
}

bool CatalogManager::syncCatalogFromUrl(
    const String& url,
    const std::function<void(uint32_t bytes)>& onProgress
) {
    if (!_sdMounted || url.length() == 0) return false;

    AudioFileSourceHTTPS src;
    if (!src.open(url.c_str())) {
        return false;
    }

    String tmpPath = String(SD_CATALOG_PATH) + ".tmp";
    File out = SD.open(tmpPath.c_str(), FILE_WRITE);
    if (!out) {
        src.close();
        return false;
    }

    uint8_t buf[1024];
    uint32_t total = 0;
    bool headerChecked = false;
    bool validHeader = false;

    while (src.isOpen()) {
        uint32_t n = src.read(buf, sizeof(buf));
        if (n == 0) break;
        if (!headerChecked) {
            headerChecked = true;
            validHeader = (n >= 15 && memcmp(buf, "#CLASSICALS_TSV", 15) == 0);
            if (!validHeader) break;
        }
        if (out.write(buf, n) != n) {
            validHeader = false;
            break;
        }
        total += n;
        if (onProgress) onProgress(total);
        yield();
    }

    out.close();
    src.close();

    if (!validHeader || total < 128) {
        SD.remove(tmpPath.c_str());
        return false;
    }

    if (SD.exists(SD_CATALOG_PATH)) SD.remove(SD_CATALOG_PATH);
    if (!SD.rename(tmpPath.c_str(), SD_CATALOG_PATH)) {
        return false;
    }
    return reload();
}
