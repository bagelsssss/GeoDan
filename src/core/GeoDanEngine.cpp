#include "GeoDanEngine.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>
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

void GeoDanEngine::setPersistencePath(const std::filesystem::path& filePath) {
    std::lock_guard lock(m_cacheMutex);
    m_persistencePath = filePath;
    loadFromDiskLocked();
}

void GeoDanEngine::loadFromDiskLocked() {
    if (m_persistencePath.empty() || !std::filesystem::exists(m_persistencePath)) {
        return;
    }

    std::ifstream in(m_persistencePath);
    if (!in) return;

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;

        std::istringstream ss(line);
        int64_t lvlId = 0;
        uint64_t objHash = 0;
        uint32_t algoVer = 0;
        int isValidFlag = 1;
        double danScore = 1.0;
        double overallDemand = 0.0;
        uint32_t mainSkillRaw = 0;
        uint32_t lengthRaw = 0;

        if (!(ss >> lvlId >> objHash >> algoVer >> isValidFlag >> danScore >> overallDemand >> mainSkillRaw >> lengthRaw)) {
            continue;
        }
        if (algoVer != kAlgorithmVersion) {
            continue;
        }

        LevelAnalysisResult res;
        res.levelId = lvlId;
        res.objectHash = objHash;
        res.algorithmVersion = algoVer;

        if (isValidFlag == 0) {
            res.hitboarder.status = hitboarder::AnalysisStatus::LowConfidenceHeavyTriggers;
            res.hitboarder.statusMessage =
                "Not rated: part of this level could not be simulated and was estimated (low confidence).";
            res.dan.isValid = false;
            res.dan.statusMessage = res.hitboarder.statusMessage;
            res.gdodcd.isValid = false;
            m_cache[CacheKey{lvlId, objHash, algoVer}] = std::move(res);
            continue;
        }

        res.dan.isValid = true;
        dan::DanAnalyzer::mapScoreToBadge(danScore, res.dan);

        res.gdodcd.isValid = true;
        res.gdodcd.overallDemand = overallDemand;
        if (mainSkillRaw < gdodcd::kSkillsetCount) {
            res.gdodcd.mainSkillset = static_cast<gdodcd::SkillsetId>(mainSkillRaw);
        }
        res.gdodcd.lengthTag = static_cast<gdodcd::LengthTag>(lengthRaw);

        size_t skillCount = 0;
        if (ss >> skillCount && skillCount == gdodcd::kSkillsetCount) {
            for (size_t i = 0; i < skillCount; ++i) {
                double sc = 0.0;
                if (ss >> sc) {
                    res.gdodcd.skillsetScores[i].id = static_cast<gdodcd::SkillsetId>(i);
                    res.gdodcd.skillsetScores[i].score = sc;
                }
            }
        }

        size_t sliceCount = 0;
        if (ss >> sliceCount) {
            res.gdodcd.slices.reserve(sliceCount);
            for (size_t i = 0; i < sliceCount; ++i) {
                double sd = 0.0;
                if (ss >> sd) {
                    gdodcd::DemandSlice ds{};
                    ds.sliceIndex = static_cast<uint32_t>(i);
                    ds.sliceDemand = sd;
                    res.gdodcd.slices.push_back(ds);
                }
            }
        }

        m_cache[CacheKey{lvlId, objHash, algoVer}] = std::move(res);
    }
}

void GeoDanEngine::saveToDiskLocked() const {
    if (m_persistencePath.empty()) return;

    std::error_code ec;
    std::filesystem::create_directories(m_persistencePath.parent_path(), ec);

    std::ofstream out(m_persistencePath, std::ios::trunc);
    if (!out) return;

    out << "# GeoDan Persistent Cache v" << kAlgorithmVersion << "\n";
    for (const auto& [key, res] : m_cache) {
        const bool isRated = res.dan.isValid && res.gdodcd.isValid;
        const bool isUnratedLowConf =
            !res.dan.isValid &&
            res.hitboarder.status == hitboarder::AnalysisStatus::LowConfidenceHeavyTriggers;
        if (!isRated && !isUnratedLowConf) continue;

        out << key.levelId << ' '
            << key.objectHash << ' '
            << key.algorithmVersion << ' '
            << (isRated ? 1 : 0) << ' '
            << res.dan.danScore << ' '
            << res.gdodcd.overallDemand << ' '
            << static_cast<uint32_t>(res.gdodcd.mainSkillset) << ' '
            << static_cast<uint32_t>(res.gdodcd.lengthTag) << ' '
            << gdodcd::kSkillsetCount;

        for (size_t i = 0; i < gdodcd::kSkillsetCount; ++i) {
            out << ' ' << res.gdodcd.skillsetScores[i].score;
        }

        out << ' ' << res.gdodcd.slices.size();
        for (const auto& sl : res.gdodcd.slices) {
            out << ' ' << sl.sliceDemand;
        }
        out << '\n';
    }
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
    saveToDiskLocked();
}

LevelAnalysisResult GeoDanEngine::evaluateSync(
    std::string_view rawLevelString,
    int64_t levelId,
    std::string_view levelName,
    const AnalysisRequestOptions& reqOptions
) {
    const uint64_t objHash = hashString(rawLevelString);
    if (!reqOptions.forceRecompute) {
        if (auto cached = getCached(levelId, objHash)) {
            return *cached;
        }
    }

    hitboarder::SimulationParams simParams{};
    simParams.beamWidth = std::clamp<uint32_t>(reqOptions.beamWidth, 32, 256);

    LevelAnalysisResult result;
    result.levelId = levelId;
    result.objectHash = objHash;
    result.algorithmVersion = kAlgorithmVersion;

    result.hitboarder = hitboarder::HitboarderAnalyzer::analyze(rawLevelString, levelId, levelName, simParams);
    result.memory = memory::MemoryAnalyzer::analyze(result.hitboarder);

    // Stage 7: Extract song beats if audio file path was supplied
    gdodcd::GDodcdOptions gdOptions{};
    if (!reqOptions.audioFilePath.empty() && result.memory.isValid) {
        gdOptions.audioBeatTimestampsSec = audio::AudioAnalyzer::extractBeatTimestamps(
            reqOptions.audioFilePath,
            result.hitboarder.metadata.songOffsetSec,
            result.hitboarder.metadata.estimatedDurationSec + 5.0
        );
    }

    result.gdodcd = gdodcd::GDodcdAnalyzer::analyze(result.hitboarder, result.memory, gdOptions);
    result.dan = dan::DanAnalyzer::analyze(result.hitboarder, result.memory);

    // A run that needed the trigger-bypass fallback has teleported segments with no inputs.
    // Those segments would otherwise show up as a flat, falsely confident rating, so suppress it.
    if (result.hitboarder.status == hitboarder::AnalysisStatus::LowConfidenceHeavyTriggers) {
        result.hitboarder.statusMessage =
            "Not rated: part of this level could not be simulated and was estimated (low confidence).";
        result.dan = dan::DanResult{};
        result.dan.isValid = false;
        result.dan.statusMessage = result.hitboarder.statusMessage;
    }

    {
        std::lock_guard lock(m_cacheMutex);
        m_cache[CacheKey{levelId, objHash, kAlgorithmVersion}] = result;
        saveToDiskLocked();
    }

    return result;
}

void GeoDanEngine::analyzeAsync(
    std::string rawLevelString,
    int64_t levelId,
    std::string levelName,
    std::function<void(LevelAnalysisResult)> onComplete,
    AnalysisRequestOptions reqOptions
) {
    const uint64_t objHash = hashString(rawLevelString);
    if (!reqOptions.forceRecompute) {
        if (auto cached = getCached(levelId, objHash)) {
            if (onComplete) {
                onComplete(*cached);
            }
            return;
        }
    }

    std::thread([this,
                 data = std::move(rawLevelString),
                 levelId,
                 name = std::move(levelName),
                 cb = std::move(onComplete),
                 opts = std::move(reqOptions)]() {
        LevelAnalysisResult res = evaluateSync(data, levelId, name, opts);
        if (cb) {
            cb(std::move(res));
        }
    }).detach();
}

} // namespace geodan
