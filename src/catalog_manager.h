#pragma once

#include <Arduino.h>
#include <functional>
#include <vector>

#include "app_types.h"

class CatalogManager {
public:
    bool begin(bool sdMounted);
    bool reload();

    bool isUsingSD() const { return _usingSD; }
    bool isSdMounted() const { return _sdMounted; }
    size_t getComposerCount() const { return _composers.size(); }
    size_t getTotalTrackCount() const { return _totalTracks; }
    const std::vector<ComposerEntry>& getComposers() const { return _composers; }

    // Loads tracks for a given composer index into outTracks (max ~120)
    void getTracksForComposer(size_t composerIdx, std::vector<TrackItem>& outTracks) const;

    // Case-insensitive substring search across composer/work/title
    void searchTracks(const String& query, std::vector<TrackItem>& outTracks, size_t maxResults = 40) const;

    // Lists offline .mp3 files cached in /classicals/ on microSD
    void getOfflineTracks(std::vector<TrackItem>& outTracks) const;

    // Resolves the full HTTPS URL for a catalog track
    String resolveTrackUrl(const TrackItem& track) const;

    // Builds deterministic microSD cache path (/classicals/<name>.mp3)
    String buildCachePath(const TrackItem& track) const;

    // Checks whether a track is already cached on microSD
    bool isTrackCached(const TrackItem& track) const;

    // Downloads latest catalog.tsv from HTTPS URL directly onto microSD
    bool syncCatalogFromUrl(
        const String& url,
        const std::function<void(uint32_t bytes)>& onProgress = nullptr
    );

private:
    bool indexFromSD();
    void indexFromEmbedded();
    static void splitTabs(const String& line, String* parts, size_t maxParts, size_t& outCount);
    static uint32_t fnv1aHash(const String& s);
    static String sanitizeFilename(const String& s, size_t maxLen);

    bool _sdMounted = false;
    bool _usingSD = false;
    size_t _totalTracks = 0;
    std::vector<String> _servers;
    std::vector<ComposerEntry> _composers;
};
