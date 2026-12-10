#pragma once

#include "hitboarder/HitboarderAnalyzer.hpp"
#include "memory/MemoryAnalyzer.hpp"
#include "gdodcd/GDodcdAnalyzer.hpp"
#include "dan/DanAnalyzer.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

namespace geodan {

inline constexpr uint32_t kAlgorithmVersion = 1;

struct LevelAnalysisResult {
    int64_t levelId = 0;
    uint64_t objectHash = 0;
    uint32_t algorithmVersion = kAlgorithmVersion;

    hitboarder::HitboarderSummary hitboarder;
    memory::MemoryReport memory;
    gdodcd::GDodcdProfile gdodcd;
    dan::DanResult dan;
};

struct CacheKey {
    int64_t levelId = 0;
    uint64_t objectHash = 0;
    uint32_t algorithmVersion = kAlgorithmVersion;

    bool operator==(const CacheKey& other) const noexcept {
        return levelId == other.levelId &&
               objectHash == other.objectHash &&
               algorithmVersion == other.algorithmVersion;
    }
};

struct CacheKeyHash {
    size_t operator()(const CacheKey& k) const noexcept {
        size_t h = static_cast<size_t>(k.levelId) * 11400714819323198485ULL;
        h ^= static_cast<size_t>(k.objectHash) + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
        h ^= static_cast<size_t>(k.algorithmVersion) * 2654435761ULL;
        return h;
    }
};

class GeoDanEngine {
public:
    static GeoDanEngine& get();

    // Configure optional persistent cache file path (e.g., Mod::get()->getSaveDir() / "geodan_cache.tsv")
    void setPersistencePath(const std::filesystem::path& filePath);

    [[nodiscard]] LevelAnalysisResult evaluateSync(
        std::string_view rawLevelString,
        int64_t levelId,
        std::string_view levelName,
        bool forceRecompute = false
    );

    void analyzeAsync(
        std::string rawLevelString,
        int64_t levelId,
        std::string levelName,
        std::function<void(LevelAnalysisResult)> onComplete,
        bool forceRecompute = false
    );

    [[nodiscard]] std::optional<LevelAnalysisResult> getCached(
        int64_t levelId,
        uint64_t objectHash
    ) const;

    void clearCache();

private:
    GeoDanEngine() = default;
    static uint64_t hashString(std::string_view sv) noexcept;
    void loadFromDiskLocked();
    void saveToDiskLocked() const;

    mutable std::mutex m_cacheMutex;
    std::unordered_map<CacheKey, LevelAnalysisResult, CacheKeyHash> m_cache;
    std::filesystem::path m_persistencePath;
};

} // namespace geodan
