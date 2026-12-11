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
#include <vector>

namespace geodan {

<<<<<<< HEAD
inline constexpr uint32_t kAlgorithmVersion = 4;
=======
inline constexpr uint32_t kAlgorithmVersion = 7;
>>>>>>> origin/gemini-implementation/blast-processing-fix

struct AnalysisRequestOptions {
    bool forceRecompute = false;
    uint32_t beamWidth = 256;
    std::string audioFilePath;
};

struct AnalysisProgress {
    bool active = false;
    int stage = 0;          // 1..4
    float fraction = 0.f;   // 0.0..1.0
    std::string statusText;
    std::vector<float> previewCurve;
    std::optional<hitboarder::LiveSimulationSnapshot> liveViewport;
};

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

    void setPersistencePath(const std::filesystem::path& filePath);

    [[nodiscard]] LevelAnalysisResult evaluateSync(
        std::string_view rawLevelString,
        int64_t levelId,
        std::string_view levelName,
        const AnalysisRequestOptions& reqOptions = {}
    );

    void analyzeAsync(
        std::string rawLevelString,
        int64_t levelId,
        std::string levelName,
        std::function<void(LevelAnalysisResult)> onComplete,
        AnalysisRequestOptions reqOptions = {}
    );

    [[nodiscard]] std::optional<LevelAnalysisResult> getCached(
        int64_t levelId,
        uint64_t objectHash
    ) const;

    [[nodiscard]] AnalysisProgress getProgress(int64_t levelId) const;

    void clearCache();

private:
    GeoDanEngine() = default;
    static uint64_t hashString(std::string_view sv) noexcept;
    void updateProgress(int64_t levelId, AnalysisProgress prog);
    void clearProgress(int64_t levelId);
    void loadFromDiskLocked();
    void saveToDiskLocked() const;

    mutable std::mutex m_cacheMutex;
    std::unordered_map<CacheKey, LevelAnalysisResult, CacheKeyHash> m_cache;
    std::filesystem::path m_persistencePath;

    mutable std::mutex m_progressMutex;
    std::unordered_map<int64_t, AnalysisProgress> m_progressMap;
};

} // namespace geodan
