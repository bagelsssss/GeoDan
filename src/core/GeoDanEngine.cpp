#include "GeoDanEngine.hpp"
#include "audio/AudioAnalyzer.hpp"

#include <chrono>
#include <fmt/format.h>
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

void GeoDanEngine::updateProgress(int64_t levelId, AnalysisProgress prog) {
    std::lock_guard lock(m_progressMutex);
    m_progressMap[levelId] = std::move(prog);
}

void GeoDanEngine::clearProgress(int64_t levelId) {
    std::lock_guard lock(m_progressMutex);
    m_progressMap.erase(levelId);
}

AnalysisProgress GeoDanEngine::getProgress(int64_t levelId) const {
    std::lock_guard lock(m_progressMutex);
    auto it = m_progressMap.find(levelId);
    if (it != m_progressMap.end()) {
        return it->second;
    }
    return AnalysisProgress{};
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
                double activeSec = 0.0;
                if (ss >> sc >> activeSec) {
                    res.gdodcd.skillsetScores[i].id = static_cast<gdodcd::SkillsetId>(i);
                    res.gdodcd.skillsetScores[i].score = sc;
                    res.gdodcd.skillsetScores[i].activeTimeSec = activeSec;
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

        double durSec = 0.0;
        if (ss >> durSec) {
            res.gdodcd.analysisDurationSec = durSec;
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
            out << ' ' << res.gdodcd.skillsetScores[i].score
                << ' ' << res.gdodcd.skillsetScores[i].activeTimeSec;
        }

        out << ' ' << res.gdodcd.slices.size();
        for (const auto& sl : res.gdodcd.slices) {
            out << ' ' << sl.sliceDemand;
        }
        out << ' ' << res.gdodcd.analysisDurationSec << '\n';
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

    const auto startClock = std::chrono::steady_clock::now();

    LevelAnalysisResult result;
    result.levelId = levelId;
    result.objectHash = objHash;
    result.algorithmVersion = kAlgorithmVersion;

    // Stage 1: Hitboarder 240 TPS Simulation & Frame-Window Probing
    updateProgress(levelId, AnalysisProgress{
        .active = true,
        .stage = 1,
        .fraction = 0.22f,
        .statusText = "Stage 1/4: Simulating 240 TPS physics...",
        .previewCurve = {0.15f, 0.28f, 0.22f, 0.35f}
    });
    hitboarder::SimulationParams simParams{};
    if (reqOptions.beamWidth > 0) {
        simParams.beamWidth = reqOptions.beamWidth;
    }
    std::optional<hitboarder::LiveSimulationSnapshot> lastSnap;
    simParams.progressCallback = [this, levelId, &lastSnap](const hitboarder::LiveSimulationSnapshot& snap) {
        lastSnap = snap;
        const float ratio = static_cast<float>(std::clamp(snap.currentX / std::max(1.0, snap.targetEndX), 0.0, 1.0));
        updateProgress(levelId, AnalysisProgress{
            .active = true,
            .stage = 1,
            .fraction = 0.08f + 0.44f * ratio,
            .statusText = fmt::format("Stage 1/4: 240 TPS ({:.0f}%) | Beams: {}", ratio * 100.f, snap.activeBranchCount),
            .previewCurve = {},
            .liveViewport = snap
        });
    };
    result.hitboarder = hitboarder::HitboarderAnalyzer::analyze(rawLevelString, levelId, levelName, simParams);

    // Build preview curve from surviving path timeline elevation/activity
    std::vector<float> pathPreview;
    if (!result.hitboarder.candidatePaths.empty()) {
        const auto& tl = result.hitboarder.candidatePaths.front().timeline;
        const size_t step = std::max<size_t>(1, tl.size() / 24);
        for (size_t i = 0; i < tl.size(); i += step) {
            pathPreview.push_back(static_cast<float>(std::clamp(tl[i].y / 300.0, 0.08, 0.95)));
        }
    }

    // Stage 2: Route Selection (Memory calculation disabled per user spec)
    updateProgress(levelId, AnalysisProgress{
        .active = true,
        .stage = 2,
        .fraction = 0.52f,
        .statusText = "Stage 2/4: Selecting intended path...",
        .previewCurve = pathPreview,
        .liveViewport = lastSnap
    });
    result.memory = memory::MemoryAnalyzer::analyze(result.hitboarder);

    // Stage 3: Audio Beat Extraction + Per-Skillset Graphs & Averaged GDodc'd!
    updateProgress(levelId, AnalysisProgress{
        .active = true,
        .stage = 3,
        .fraction = 0.78f,
        .statusText = "Stage 3/4: Scoring skillset graphs & beats...",
        .previewCurve = pathPreview,
        .liveViewport = lastSnap
    });

    gdodcd::GDodcdOptions gdOptions;
    if (!reqOptions.audioFilePath.empty()) {
        gdOptions.audioBeatTimestampsSec = audio::AudioAnalyzer::extractBeatTimestamps(
            reqOptions.audioFilePath,
            result.hitboarder.metadata.songOffsetSec,
            std::max(60.0, result.hitboarder.metadata.estimatedDurationSec + 10.0)
        );
    }

    result.gdodcd = gdodcd::GDodcdAnalyzer::analyze(result.hitboarder, result.memory, gdOptions);

    // Stage 4: Dan Tier Calculation
    updateProgress(levelId, AnalysisProgress{
        .active = true,
        .stage = 4,
        .fraction = 0.94f,
        .statusText = "Stage 4/4: Calculating Dan tier...",
        .previewCurve = pathPreview,
        .liveViewport = lastSnap
    });
    result.dan = dan::DanAnalyzer::analyze(result.hitboarder, result.memory);

    const auto endClock = std::chrono::steady_clock::now();
    const double elapsedSec = std::chrono::duration<double>(endClock - startClock).count();
    result.gdodcd.analysisDurationSec = elapsedSec;

    clearProgress(levelId);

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

    updateProgress(levelId, AnalysisProgress{
        .active = true,
        .stage = 1,
        .fraction = 0.08f,
        .statusText = "Stage 1/4: Decompressing & parsing objects...",
        .previewCurve = {0.10f, 0.18f}
    });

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
