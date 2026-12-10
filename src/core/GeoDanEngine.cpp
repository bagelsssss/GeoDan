#include "GeoDanEngine.hpp"

#include <thread>

namespace geodan {

GeoDanEngine& GeoDanEngine::get() {
    static GeoDanEngine instance;
    return instance;
}

uint64_t GeoDanEngine::hashString(std::string_view sv) noexcept {
    uint64_t hash = 14695981039346656037ULL;
    for (unsigned char c : sv) {
        hash ^= static_cast<uint64_t>(c);
        hash *= 1099511628211ULL;
    }
    return hash;
}

std::optional<LevelAnalysisResult> GeoDanEngine::getCached(
    int64_t levelId,
    uint64_t objectHash
) const {
    std::lock_guard lock(m_cacheMutex);
    const CacheKey key{levelId, objectHash, kAlgorithmVersion};
    auto it = m_cache.find(key);
    if (it != m_cache.end()) {
        return it->second;
    }
    return std::nullopt;
}

void GeoDanEngine::clearCache() {
    std::lock_guard lock(m_cacheMutex);
    m_cache.clear();
}

LevelAnalysisResult GeoDanEngine::evaluateSync(
    std::string_view rawLevelString,
    int64_t levelId,
    std::string_view levelName
) {
    const uint64_t objHash = hashString(rawLevelString);
    if (auto cached = getCached(levelId, objHash)) {
        return *cached;
    }

    LevelAnalysisResult result;
    result.levelId = levelId;
    result.objectHash = objHash;
    result.algorithmVersion = kAlgorithmVersion;

    // Stage 1: Hitboarder Analyzer
    result.hitboarder = hitboarder::HitboarderAnalyzer::analyze(rawLevelString, levelId, levelName);

    // Stage 2: Memory Analyzer
    result.memory = memory::MemoryAnalyzer::analyze(result.hitboarder);

    // Stage 3 & Stage 4: Independent Parallel Analyzers
    result.gdodcd = gdodcd::GDodcdAnalyzer::analyze(result.hitboarder, result.memory);
    result.dan = dan::DanAnalyzer::analyze(result.hitboarder, result.memory);

    {
        std::lock_guard lock(m_cacheMutex);
        m_cache[CacheKey{levelId, objHash, kAlgorithmVersion}] = result;
    }

    return result;
}

void GeoDanEngine::analyzeAsync(
    std::string rawLevelString,
    int64_t levelId,
    std::string levelName,
    std::function<void(LevelAnalysisResult)> onComplete
) {
    const uint64_t objHash = hashString(rawLevelString);
    if (auto cached = getCached(levelId, objHash)) {
        if (onComplete) {
            onComplete(*cached);
        }
        return;
    }

    std::thread([this,
                 data = std::move(rawLevelString),
                 levelId,
                 name = std::move(levelName),
                 cb = std::move(onComplete)]() {
        LevelAnalysisResult res = evaluateSync(data, levelId, name);
        if (cb) {
            cb(std::move(res));
        }
    }).detach();
}

} // namespace geodan
