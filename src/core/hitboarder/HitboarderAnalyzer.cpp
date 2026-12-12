#include "HitboarderAnalyzer.hpp"

#include <algorithm>
#include <cmath>

namespace geodan::hitboarder {

HitboarderSummary HitboarderAnalyzer::analyze(
    std::string_view rawLevelData,
    int64_t levelId,
    std::string_view levelName,
    const SimulationParams& params
) {
    HitboarderSummary summary = LevelParser::parseRawLevelString(rawLevelData, levelId, levelName);
    if (summary.status != AnalysisStatus::Ok) {
        return summary;
    }

    PhysicsEngine::solveLevel(summary, params);
    if (summary.candidatePaths.empty()) {
        return summary;
    }

    for (auto& path : summary.candidatePaths) {
        refineInputWindowsAndCps(summary, path, params);
    }

    detectAndRankSecretWays(summary);
    return summary;
}

void HitboarderAnalyzer::refineInputWindowsAndCps(
    HitboarderSummary& summary,
    CandidatePath& path,
    const SimulationParams& params
) {
    if (path.inputWindows.empty()) {
        path.peakCps = 0.0;
        path.averageCps = 0.0;
        return;
    }

    double maxRolling = 0.0;
    for (size_t i = 0; i < path.inputWindows.size(); ++i) {
        const double tCenter = path.inputWindows[i].timeSec;
        uint32_t countInWindow = 0;
        for (size_t j = 0; j < path.inputWindows.size(); ++j) {
            if (std::abs(path.inputWindows[j].timeSec - tCenter) <= 0.5) {
                countInWindow++;
            }
        }
        path.inputWindows[i].rollingCps = static_cast<double>(countInWindow);
        if (path.inputWindows[i].rollingCps > maxRolling) {
            maxRolling = path.inputWindows[i].rollingCps;
        }
    }

    path.peakCps = maxRolling;
    const double activeDuration = std::max(1.0, summary.metadata.estimatedDurationSec);
    path.averageCps = static_cast<double>(path.inputWindows.size()) / activeDuration;

    for (auto& win : path.inputWindows) {
        auto it = std::lower_bound(
            path.timeline.begin(),
            path.timeline.end(),
            win.startTick,
            [](const PlayerState& s, uint32_t tick) { return s.tick < tick; }
        );
        if (it != path.timeline.begin()) {
            --it;
        }
        if (it == path.timeline.end()) continue;

        const PlayerState baseState = *it;
        const double localMinX = baseState.x - 60.0;
        const double localMaxX = baseState.x + 260.0;

        auto bBegin = std::lower_bound(
            summary.borders.begin(), summary.borders.end(), localMinX,
            [](const BorderBox& b, double x) { return b.bounds.maxX < x; }
        );
        auto bEnd = std::upper_bound(
            bBegin, summary.borders.end(), localMaxX,
            [](double x, const BorderBox& b) { return x < b.bounds.minX; }
        );

        auto pBegin = std::lower_bound(
            summary.portals.begin(), summary.portals.end(), localMinX,
            [](const PortalObject& p, double x) { return p.bounds.maxX < x; }
        );
        auto pEnd = std::upper_bound(
            pBegin, summary.portals.end(), localMaxX,
            [](double x, const PortalObject& p) { return x < p.bounds.minX; }
        );

        auto iBegin = std::lower_bound(
            summary.interactives.begin(), summary.interactives.end(), localMinX,
            [](const InteractiveObject& o, double x) { return o.bounds.maxX < x; }
        );
        auto iEnd = std::upper_bound(
            iBegin, summary.interactives.end(), localMaxX,
            [](double x, const InteractiveObject& o) { return x < o.bounds.minX; }
        );

        std::span<const BorderBox> localBorders(bBegin, bEnd);
        std::span<const PortalObject> localPortals(pBegin, pEnd);
        std::span<const InteractiveObject> localInteractives(iBegin, iEnd);

        uint32_t survivingOffsets = 0;
        uint32_t firstValidTick = win.startTick;
        uint32_t lastValidTick = win.startTick;

        for (int offset = -12; offset <= 12; ++offset) {
            const int64_t targetTick = static_cast<int64_t>(win.startTick) + offset;
            if (targetTick < static_cast<int64_t>(baseState.tick)) continue;

            PlayerState probe = baseState;
            bool alive = true;
            for (int step = 0; step < 36; ++step) {
                const bool clickNow = (static_cast<int64_t>(probe.tick + 1) == targetTick);
                const bool holdNow = (static_cast<int64_t>(probe.tick + 1) >= targetTick) && win.isHoldAction;
                bool dummyOrb = false;
                bool dummyCoin = false;
                double dummyDist = 1e9;

                if (!PhysicsEngine::stepTick(
                    probe, holdNow, clickNow,
                    localBorders, localPortals, localInteractives,
                    params.floorY, params.ceilingY,
                    dummyOrb, dummyCoin, dummyDist
                )) {
                    alive = false;
                    break;
                }
            }

            if (alive) {
                if (survivingOffsets == 0) {
                    firstValidTick = static_cast<uint32_t>(targetTick);
                }
                lastValidTick = static_cast<uint32_t>(targetTick);
                survivingOffsets++;
            }
        }

        win.validTickSpan = std::max<uint32_t>(1, survivingOffsets);
        win.startTick = firstValidTick;
        win.endTick = lastValidTick;
        win.windowDurationMs = static_cast<double>(win.validTickSpan) * kDt * 1000.0;
    }
}

void HitboarderAnalyzer::detectAndRankSecretWays(HitboarderSummary& summary) {
    if (summary.candidatePaths.empty()) return;

    if (summary.candidatePaths.size() > 1) {
        double maxPathClicks = 0.0;
        for (const auto& p : summary.candidatePaths) {
            maxPathClicks = std::max(maxPathClicks, static_cast<double>(p.inputWindows.size()));
        }

        for (auto& p : summary.candidatePaths) {
            if (maxPathClicks >= 4.0 &&
                static_cast<double>(p.inputWindows.size()) < (0.25 * maxPathClicks)) {
                p.isLikelySecretWay = true;
            }
        }

        std::stable_sort(summary.candidatePaths.begin(), summary.candidatePaths.end(),
            [](const CandidatePath& a, const CandidatePath& b) {
                if (a.isLikelySecretWay != b.isLikelySecretWay) {
                    return a.isLikelySecretWay < b.isLikelySecretWay;
                }
                return a.totalStrain < b.totalStrain;
            });
    }

    for (auto& p : summary.candidatePaths) {
        double confidence = 1.0;
        if (p.isCheeseRoute) confidence *= 0.4;
        if (p.usedTriggerBypass) confidence *= 0.5;
        if (p.isLikelySecretWay) confidence *= 0.7;
        p.pathConfidence = confidence;
    }

    for (uint32_t i = 0; i < summary.candidatePaths.size(); ++i) {
        summary.candidatePaths[i].pathId = i;
    }
}

} // namespace geodan::hitboarder
