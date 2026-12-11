#include "GDodcdAnalyzer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace geodan::gdodcd {

namespace {

constexpr double kSliceWindowSec = 2.0;
constexpr double kSliceStepSec = 0.5;
// A click counts as a timing when its frame window is under 20 frames @ 240Hz (~83.3 ms).
// Narrower windows score higher; the score reaches zero at 20 frames.
constexpr double kTimingWindowFrames = 20.0;
constexpr double kTimingWindowMaxMs = kTimingWindowFrames * (1000.0 / 240.0);
constexpr double kTimingScoreMax = 26.0;
constexpr double kTimingScoreExp = 1.35;

// Timing value for a click window of `frames240` frames (1 frame = best, 20 = zero).
inline double timingValueForFrames(double frames240) {
    const double f = std::max(1.0, frames240);
    return kTimingScoreMax * std::pow(std::max(0.0, (kTimingWindowFrames - f) / (kTimingWindowFrames - 1.0)), kTimingScoreExp);
}

SkillsetId gamemodeToSkillset(hitboarder::Gamemode mode) noexcept {
    switch (mode) {
        case hitboarder::Gamemode::Cube:     return SkillsetId::Cube;
        case hitboarder::Gamemode::Ship:     return SkillsetId::Ship;
        case hitboarder::Gamemode::Ball:     return SkillsetId::Ball;
        case hitboarder::Gamemode::UFO:      return SkillsetId::UFO;
        case hitboarder::Gamemode::Wave:     return SkillsetId::Wave;
        case hitboarder::Gamemode::Robot:    return SkillsetId::Robot;
        case hitboarder::Gamemode::Spider:   return SkillsetId::Spider;
        case hitboarder::Gamemode::OldSwing: return SkillsetId::OldSwing;
        case hitboarder::Gamemode::NewSwing: return SkillsetId::NewSwing;
        case hitboarder::Gamemode::Unknown:  return SkillsetId::Cube;
    }
    return SkillsetId::Cube;
}

bool isVisualFlashTriggerId(int32_t id) noexcept {
    switch (id) {
        case 29: case 30: case 105: case 744: case 899: case 900:
        case 915: case 1006: case 1007: case 2903: case 3602:
            return true;
        default:
            return false;
    }
}

bool isGimmickTriggerId(int32_t id) noexcept {
    switch (id) {
        case 1917: case 2900: case 2901: // Reverse / Arrow triggers
        case 1049: case 901: case 1268:  // Toggle / Move / Spawn
        case 1814: case 1817: case 1914: // Follow / Pickup / Camera
        case 3004: case 3005:            // Spider orb/pad
            return true;
        default:
            return false;
    }
}

} // namespace

LengthTag GDodcdAnalyzer::classifyLength(double durationSec) noexcept {
    if (durationSec < 30.0) return LengthTag::Short;
    if (durationSec < 60.0) return LengthTag::Medium;
    if (durationSec < 120.0) return LengthTag::Long;
    if (durationSec < 180.0) return LengthTag::XL;
    if (durationSec < 300.0) return LengthTag::XXL;
    return LengthTag::XXLPlus;
}

double GDodcdAnalyzer::powerMean(const std::vector<double>& values, double p) noexcept {
    if (values.empty()) return 0.0;
    double sum = 0.0;
    for (double v : values) {
        if (v > 0.0) {
            sum += std::pow(v, p);
        }
    }
    if (sum <= 0.0) return 0.0;
    return std::pow(sum / static_cast<double>(values.size()), 1.0 / p);
}

double GDodcdAnalyzer::aggregateSkillsetGraph(const std::vector<double>& graph) noexcept {
    if (graph.empty()) return 0.0;
    // MinaCalc-inspired blend: sustained endurance (p=2.6) + burst peak (p=5.0)
    // A skillset that stays elevated across the whole level (e.g. 3x Fast-Paced)
    // naturally outscores a skillset that only spikes once (e.g. a single Timings chokepoint).
    const double sustained = powerMean(graph, 2.6);
    const double burst = powerMean(graph, 5.0);
    return 0.62 * sustained + 0.38 * burst;
}

GDodcdProfile GDodcdAnalyzer::analyze(
    const hitboarder::HitboarderSummary& hitboarderSummary,
    const memory::MemoryReport& memoryReport,
    const GDodcdOptions& options
) {
    GDodcdProfile profile;
    for (size_t i = 0; i < kSkillsetCount; ++i) {
        profile.skillsetScores[i].id = static_cast<SkillsetId>(i);
    }

    if (!memoryReport.isValid || memoryReport.mainIntendedPath.timeline.empty()) {
        profile.isValid = false;
        profile.statusMessage = "GDodc'd skipped: invalid MemoryReport or empty main path.";
        return profile;
    }

    const auto& mainPath = memoryReport.mainIntendedPath;
    const double simEndSec = mainPath.timeline.back().timeSec;
    const double levelDuration = std::max({
        kSliceWindowSec,
        simEndSec,
        hitboarderSummary.metadata.estimatedDurationSec
    });
    profile.lengthTag = classifyLength(levelDuration);

    // Pre-sort click timestamps for fast 5.0s burst window CPS queries
    std::vector<double> clickTimes;
    clickTimes.reserve(mainPath.inputWindows.size());
    for (const auto& w : mainPath.inputWindows) {
        clickTimes.push_back(w.timeSec);
    }
    std::sort(clickTimes.begin(), clickTimes.end());

    // Pre-collect sorted audio beats for Clicksync matching
    std::vector<double> sortedBeats = options.audioBeatTimestampsSec;
    std::sort(sortedBeats.begin(), sortedBeats.end());

    std::array<double, 9> modeActiveSec{};
    uint32_t sliceIndex = 0;

    for (double tStart = 0.0; tStart < levelDuration; tStart += kSliceStepSec) {
        const double tEnd = tStart + kSliceWindowSec;
        const double tMid = 0.5 * (tStart + tEnd);

        std::array<uint32_t, 9> modeTicks{};
        double sumSpeed = 0.0;
        uint32_t totalTicksInSlice = 0;
        uint32_t modeSwitches = 0;
        bool sliceHasDual = false;
        bool sliceHasMirror = false;
        double minSliceX = 1e18;
        double maxSliceX = -1e18;
        hitboarder::Gamemode prevMode = hitboarder::Gamemode::Unknown;

        for (const auto& st : mainPath.timeline) {
            if (st.timeSec < tStart) continue;
            if (st.timeSec > tEnd) break;

            totalTicksInSlice++;
            minSliceX = std::min(minSliceX, st.x);
            maxSliceX = std::max(maxSliceX, st.x);
            sumSpeed += hitboarder::speedMultiplier(st.speed);
            if (st.isDual) sliceHasDual = true;
            if (st.isMirrored) sliceHasMirror = true;

            if (prevMode != hitboarder::Gamemode::Unknown && st.gamemode != prevMode) {
                modeSwitches++;
            }
            prevMode = st.gamemode;

            const size_t mIdx = static_cast<size_t>(st.gamemode);
            if (mIdx < modeTicks.size()) {
                modeTicks[mIdx]++;
            }
        }

        // Dominant gamemode & per-gamemode active ratio in this slice
        hitboarder::Gamemode dominantMode = hitboarder::Gamemode::Cube;
        uint32_t bestModeTicks = 0;
        for (size_t m = 0; m < modeTicks.size(); ++m) {
            if (modeTicks[m] > bestModeTicks) {
                bestModeTicks = modeTicks[m];
                dominantMode = static_cast<hitboarder::Gamemode>(m);
            }
            if (totalTicksInSlice > 0 && modeTicks[m] > 0) {
                const double ratio = static_cast<double>(modeTicks[m]) / static_cast<double>(totalTicksInSlice);
                modeActiveSec[m] += ratio * kSliceStepSec;
            }
        }

        // Evaluate clicks & frame windows in this 2.0s slice
        double peakLocalCps = 0.0;
        uint32_t clicksInSlice = 0;
        uint32_t orbOrPadClicks = 0;
        uint32_t tightTimingClicks = 0; // Frame window < 20 frames (< ~83.3ms at 240Hz)
        double minFrameWindowMs = kTimingWindowMaxMs;
        double tightTimingAccum = 0.0;
        double beatSyncScoreSum = 0.0;
        uint32_t syncedClicks = 0;

        for (const auto& win : mainPath.inputWindows) {
            if (win.timeSec < tStart) continue;
            if (win.timeSec > tEnd) break;

            clicksInSlice++;
            if (win.isOrbOrPad) orbOrPadClicks++;
            peakLocalCps = std::max(peakLocalCps, win.rollingCps);

            // 1. TIMINGS: Issued when frame window < 20 frames (< ~83.3ms @ 240Hz)
            if (win.windowDurationMs < kTimingWindowMaxMs) {
                tightTimingClicks++;
                minFrameWindowMs = std::min(minFrameWindowMs, win.windowDurationMs);
                // 1 frame -> 26.0; 10 frames -> ~7.6; 19 frames -> ~0.3; 20+ frames -> 0
                const double frames240 = win.windowDurationMs / (1000.0 / 240.0);
                tightTimingAccum += timingValueForFrames(frames240);
            }

            // 2. CLICKSYNC: Compare click timestamp against song beats/onsets (<= 45ms tolerance)
            if (!sortedBeats.empty()) {
                auto it = std::lower_bound(sortedBeats.begin(), sortedBeats.end(), win.timeSec);
                double bestDiff = 1e9;
                if (it != sortedBeats.end()) {
                    bestDiff = std::min(bestDiff, std::abs(*it - win.timeSec));
                }
                if (it != sortedBeats.begin()) {
                    bestDiff = std::min(bestDiff, std::abs(*std::prev(it) - win.timeSec));
                }
                if (bestDiff <= 0.045) {
                    syncedClicks++;
                    beatSyncScoreSum += (1.0 - (bestDiff / 0.045));
                }
            }
        }

        // 5-second sustained CPS check centered around tMid ([tMid - 2.5s, tMid + 2.5s])
        auto cLow = std::lower_bound(clickTimes.begin(), clickTimes.end(), tMid - 2.5);
        auto cHigh = std::upper_bound(clickTimes.begin(), clickTimes.end(), tMid + 2.5);
        const double effectiveSpan5s = std::min(levelDuration, tMid + 2.5) - std::max(0.0, tMid - 2.5);
        const double burst5sCps = (effectiveSpan5s >= 1.5)
            ? (static_cast<double>(std::distance(cLow, cHigh)) / effectiveSpan5s)
            : 0.0;

        const double avgSpeed = (totalTicksInSlice > 0)
            ? (sumSpeed / static_cast<double>(totalTicksInSlice))
            : 1.0;

        // ---------------------------------------------------------------------
        // REDEFINED SKILLSET FORMULAS (Each maintains its own sliceGraph)
        // ---------------------------------------------------------------------

        // 1. TIMINGS (< 20 frames @ 240Hz; the tightest click sets the worst-case score)
        double timingDemand = 0.0;
        if (tightTimingClicks > 0) {
            const double minFrames = std::max(1.0, minFrameWindowMs / (1000.0 / 240.0));
            const double worstClickScore = timingValueForFrames(minFrames);
            const double densityBonus = 1.0 + 0.18 * std::min<uint32_t>(tightTimingClicks - 1, 6);
            timingDemand = (0.65 * worstClickScore + 0.35 * (tightTimingAccum / tightTimingClicks)) * densityBonus;
        }

        // 2. HIGH CPS (6-8+ CPS held over time; >= 7 CPS in 5s burst bumps graph;
        //    independent of speed tier; discounted when gamemodes switch frequently)
        double cpsDemand = 0.0;
        const double effectiveCps = std::max(peakLocalCps, burst5sCps);
        if (effectiveCps >= 5.5 || burst5sCps >= 5.5) {
            const double baseCps = std::max(0.0, effectiveCps - 4.5) * 3.1;
            const double burst5sBoost = (burst5sCps >= 7.0)
                ? (1.0 + (burst5sCps - 6.5) * 0.45)
                : ((burst5sCps >= 6.0) ? 1.12 : 1.0);
            // High CPS gameplay shouldn't rapidly switch gamemodes (Flow does)
            const double modeSwitchDiscount = (modeSwitches >= 2)
                ? (1.0 / (1.0 + 0.38 * static_cast<double>(modeSwitches - 1)))
                : 1.0;
            cpsDemand = baseCps * burst5sBoost * modeSwitchDiscount;
        }

        // 3. FAST-PACED (Mixture of 2x/3x/4x speed portals + active click rate)
        double fastPacedDemand = 0.0;
        if (avgSpeed > 1.08) {
            const double speedExcess = (avgSpeed - 1.0) * 14.5; // 2x->3.5, 3x->7.3, 4x->12.3
            const double activeClickDrive = std::max(peakLocalCps, static_cast<double>(clicksInSlice) * 0.5);
            fastPacedDemand = speedExcess * (0.55 + 0.16 * activeClickDrive) + (activeClickDrive * (avgSpeed - 1.0) * 1.45);
        }

        // 4. SLOW-PACED (0.5x and 1x speed sections with active gameplay)
        double slowPacedDemand = 0.0;
        if (avgSpeed <= 1.05 && (clicksInSlice > 0 || dominantMode != hitboarder::Gamemode::Cube)) {
            const double slowFactor = (avgSpeed < 0.90) ? 1.45 : 0.95; // 0.5x stronger than 1x
            const double activity = std::max(1.5, static_cast<double>(clicksInSlice) * 1.1 + timingDemand * 0.35);
            slowPacedDemand = slowFactor * (4.2 + activity * 0.85);
        }

        // 5. FLOW (Smooth gameplay with frequent gamemode switches + rhythmic clicks)
        double flowDemand = 0.0;
        if (modeSwitches >= 2 && clicksInSlice >= 2) {
            const double rhythmBoost = (syncedClicks > 0)
                ? (1.0 + 0.25 * (beatSyncScoreSum / clicksInSlice))
                : 1.0;
            flowDemand = (static_cast<double>(modeSwitches) * 3.1 + static_cast<double>(clicksInSlice) * 1.15) *
                         std::sqrt(avgSpeed) * rhythmBoost;
        } else if (modeSwitches == 1 && clicksInSlice >= 3 && avgSpeed >= 1.15) {
            flowDemand = (3.0 + static_cast<double>(clicksInSlice) * 0.95) * std::sqrt(avgSpeed);
        }

        // 6. CLICKSYNC (Clicks aligned to song beat/rhythm)
        double clicksyncDemand = 0.0;
        if (!sortedBeats.empty() && clicksInSlice >= 2 && syncedClicks > 0) {
            const double syncRatio = static_cast<double>(syncedClicks) / static_cast<double>(clicksInSlice);
            const double avgQuality = beatSyncScoreSum / static_cast<double>(syncedClicks);
            if (syncRatio >= 0.40) {
                clicksyncDemand = (syncRatio * 10.5 + avgQuality * 4.5) *
                                  (0.75 + 0.12 * static_cast<double>(clicksInSlice));
            }
        }

        // Scan objects around [minSliceX, maxSliceX] for Circles (rolling flash), Gimmick, and Bossfight
        uint32_t flashTriggersNearSlice = 0;
        uint32_t gimmickTriggersNearSlice = 0;
        uint32_t invisibleBlocksNearSlice = 0;
        uint32_t rightScreenBossHazards = 0;
        uint32_t rightScreenMovingObjects = 0;

        if (minSliceX <= maxSliceX) {
            for (const auto& inter : hitboarderSummary.interactives) {
                const double ix = inter.bounds.centerX();
                if (ix < minSliceX - 180.0 || ix > maxSliceX + 640.0) continue;

                if (ix <= maxSliceX + 240.0) {
                    if (isVisualFlashTriggerId(inter.objectId) ||
                        (inter.kind == hitboarder::InteractiveKind::Trigger && inter.triggerDurationMs > 0 && inter.triggerDurationMs <= 450)) {
                        flashTriggersNearSlice++;
                    }
                    if (isGimmickTriggerId(inter.objectId)) {
                        gimmickTriggersNearSlice++;
                    }
                }

                // Right-side screen boss spawn/move cluster (160..640 units ahead of player)
                if (ix >= minSliceX + 160.0 && ix <= maxSliceX + 640.0 &&
                    (inter.kind == hitboarder::InteractiveKind::Trigger || inter.targetGroupId > 0)) {
                    rightScreenMovingObjects++;
                }
            }

            for (const auto& b : hitboarderSummary.borders) {
                const double bx = b.bounds.centerX();
                if (bx < minSliceX - 90.0 || bx > maxSliceX + 640.0) continue;

                if (bx <= maxSliceX + 150.0 && b.isInvisibleOrAlphaZero) {
                    invisibleBlocksNearSlice++;
                }
                // Hazards/objects grouped on the right side of the screen launching at player
                if (bx >= minSliceX + 160.0 && bx <= maxSliceX + 640.0 &&
                    b.kind == hitboarder::BorderKind::RedLethal && b.groupId > 0) {
                    rightScreenBossHazards++;
                }
            }
        }

        // 7. CIRCLES (Wave section with rolling flash effect on wave corridors)
        double circlesDemand = 0.0;
        const uint32_t waveTicks = modeTicks[static_cast<size_t>(hitboarder::Gamemode::Wave)];
        if (waveTicks > 0 && totalTicksInSlice > 0) {
            const double waveRatio = static_cast<double>(waveTicks) / static_cast<double>(totalTicksInSlice);
            if (waveRatio >= 0.35 && (flashTriggersNearSlice >= 2 || clicksInSlice >= 4)) {
                const double flashBoost = std::min(12.0, static_cast<double>(flashTriggersNearSlice) * 1.45);
                circlesDemand = waveRatio * (5.5 + flashBoost + static_cast<double>(clicksInSlice) * 0.85) * avgSpeed;
            }
        }

        // 8. GIMMICK (Abuses weird gameplay mechanics no regular level has)
        double gimmickDemand = 0.0;
        const double gimmickSignals =
            static_cast<double>(gimmickTriggersNearSlice) * 1.6 +
            static_cast<double>(invisibleBlocksNearSlice) * 0.9 +
            (orbOrPadClicks >= 3 ? static_cast<double>(orbOrPadClicks - 2) * 1.8 : 0.0) +
            (sliceHasMirror ? 3.5 : 0.0);
        if (gimmickSignals >= 2.5) {
            gimmickDemand = std::min(28.0, 3.5 + gimmickSignals * 1.55);
        }

        // 9. BOSSFIGHT (Boss cluster on right side of screen throwing hazards/objects)
        double bossfightDemand = 0.0;
        if (rightScreenBossHazards >= 2 && rightScreenMovingObjects >= 1) {
            bossfightDemand = std::min(
                28.0,
                5.0 + static_cast<double>(rightScreenBossHazards) * 1.35 +
                      static_cast<double>(rightScreenMovingObjects) * 0.95
            );
        }

        // 10. MEMORY (Discarded for now per user specification)
        const double memoryDemand = 0.0;

        // Auxiliary skillsets on the same bounded scale
        const double chokepointDemand = (tightTimingClicks >= 1 && minFrameWindowMs < 12.6)
            ? (timingDemand * 1.05)
            : 0.0;

        const double progressRatio = std::clamp(tMid / levelDuration, 0.0, 1.0);
        const double baseActivity = std::max({timingDemand, cpsDemand, fastPacedDemand, flowDemand, circlesDemand});
        const double nerveDemand = (levelDuration >= 45.0 && progressRatio >= 0.55 && baseActivity > 2.5)
            ? (baseActivity * (0.55 + 0.55 * progressRatio))
            : 0.0;

        const double learnyDemand = (avgSpeed >= 1.24 && (modeSwitches >= 2 || orbOrPadClicks >= 3))
            ? (3.5 + static_cast<double>(modeSwitches + orbOrPadClicks) * 1.35 * avgSpeed)
            : 0.0;

        const double twoPlayerDemand = hitboarderSummary.metadata.startsTwoPlayer
            ? std::max(4.0, baseActivity * 1.15)
            : 0.0;

        const double mirrorDemand = sliceHasMirror
            ? std::max(3.5, baseActivity * 1.05)
            : 0.0;

        const double dualsDemand = sliceHasDual
            ? std::max(4.5, baseActivity * 1.12 + 1.5)
            : 0.0;

        // Average active skillset graphs in this slice to form sliceDemand (GDodc'd! curve)
        const std::array<double, 15> activeSkillValues = {
            timingDemand,
            cpsDemand,
            fastPacedDemand,
            slowPacedDemand,
            flowDemand,
            clicksyncDemand,
            circlesDemand,
            gimmickDemand,
            bossfightDemand,
            chokepointDemand,
            nerveDemand,
            learnyDemand,
            twoPlayerDemand,
            mirrorDemand,
            dualsDemand
        };

        double activeSum = 0.0;
        uint32_t activeCount = 0;
        double peakSliceSkill = 0.0;
        for (double v : activeSkillValues) {
            if (v > 0.25) {
                activeSum += v;
                activeCount++;
                peakSliceSkill = std::max(peakSliceSkill, v);
            }
        }

        const double sliceAvg = (activeCount > 0)
            ? (activeSum / static_cast<double>(activeCount))
            : 0.0;
        // Blend averaged active skillset graphs with top active channel so main skillset drives OD cleanly
        const double sliceDemand = (activeCount > 0)
            ? (0.60 * sliceAvg + 0.40 * peakSliceSkill)
            : 0.0;

        DemandSlice slice{};
        slice.sliceIndex = sliceIndex++;
        slice.startTimeSec = tStart;
        slice.endTimeSec = tEnd;
        slice.sliceDemand = sliceDemand;
        slice.timingDemand = timingDemand;
        slice.cpsDemand = cpsDemand;
        slice.speedDemand = fastPacedDemand;
        slice.flowDemand = flowDemand;
        slice.memoryDemand = memoryDemand;
        slice.slowPacedDemand = slowPacedDemand;
        slice.clicksyncDemand = clicksyncDemand;
        slice.circlesDemand = circlesDemand;
        slice.gimmickDemand = gimmickDemand;
        slice.bossfightDemand = bossfightDemand;
        slice.chokepointDemand = chokepointDemand;
        slice.nerveDemand = nerveDemand;
        slice.learnyDemand = learnyDemand;
        slice.dominantMode = dominantMode;
        slice.hasDual = sliceHasDual;
        profile.slices.push_back(slice);

        // Append per-slice values to every skillset's individual graph
        profile.skillsetScores[static_cast<size_t>(SkillsetId::Overall)].sliceGraph.push_back(sliceDemand);
        profile.skillsetScores[static_cast<size_t>(SkillsetId::Timings)].sliceGraph.push_back(timingDemand);
        profile.skillsetScores[static_cast<size_t>(SkillsetId::HighCPS)].sliceGraph.push_back(cpsDemand);
        profile.skillsetScores[static_cast<size_t>(SkillsetId::FastPaced)].sliceGraph.push_back(fastPacedDemand);
        profile.skillsetScores[static_cast<size_t>(SkillsetId::SlowPaced)].sliceGraph.push_back(slowPacedDemand);
        profile.skillsetScores[static_cast<size_t>(SkillsetId::Flow)].sliceGraph.push_back(flowDemand);
        profile.skillsetScores[static_cast<size_t>(SkillsetId::Clicksync)].sliceGraph.push_back(clicksyncDemand);
        profile.skillsetScores[static_cast<size_t>(SkillsetId::Circles)].sliceGraph.push_back(circlesDemand);
        profile.skillsetScores[static_cast<size_t>(SkillsetId::Gimmicky)].sliceGraph.push_back(gimmickDemand);
        profile.skillsetScores[static_cast<size_t>(SkillsetId::Bossfight)].sliceGraph.push_back(bossfightDemand);
        profile.skillsetScores[static_cast<size_t>(SkillsetId::Memory)].sliceGraph.push_back(0.0);
        profile.skillsetScores[static_cast<size_t>(SkillsetId::Chokepoints)].sliceGraph.push_back(chokepointDemand);
        profile.skillsetScores[static_cast<size_t>(SkillsetId::NerveControl)].sliceGraph.push_back(nerveDemand);
        profile.skillsetScores[static_cast<size_t>(SkillsetId::Learny)].sliceGraph.push_back(learnyDemand);
        profile.skillsetScores[static_cast<size_t>(SkillsetId::TwoPlayer)].sliceGraph.push_back(twoPlayerDemand);
        profile.skillsetScores[static_cast<size_t>(SkillsetId::Mirror)].sliceGraph.push_back(mirrorDemand);
        profile.skillsetScores[static_cast<size_t>(SkillsetId::Duals)].sliceGraph.push_back(dualsDemand);

        // Append per-slice values to each Gamemode's own graph
        for (size_t m = 0; m < modeTicks.size(); ++m) {
            const SkillsetId gmId = gamemodeToSkillset(static_cast<hitboarder::Gamemode>(m));
            double gmSliceVal = 0.0;
            if (totalTicksInSlice > 0 && modeTicks[m] > 0) {
                const double ratio = static_cast<double>(modeTicks[m]) / static_cast<double>(totalTicksInSlice);
                double modeMult = 1.0;
                switch (static_cast<hitboarder::Gamemode>(m)) {
                    case hitboarder::Gamemode::Wave:     modeMult = 1.24; break;
                    case hitboarder::Gamemode::Ship:     modeMult = 1.18; break;
                    case hitboarder::Gamemode::NewSwing:
                    case hitboarder::Gamemode::OldSwing: modeMult = 1.16; break;
                    case hitboarder::Gamemode::UFO:      modeMult = 1.10; break;
                    case hitboarder::Gamemode::Spider:   modeMult = 1.08; break;
                    case hitboarder::Gamemode::Ball:     modeMult = 1.04; break;
                    case hitboarder::Gamemode::Robot:    modeMult = 1.02; break;
                    default:                             modeMult = 1.00; break;
                }
                gmSliceVal = ratio * std::max(1.2, sliceDemand) * modeMult;
            }
            profile.skillsetScores[static_cast<size_t>(gmId)].sliceGraph.push_back(gmSliceVal);
        }
    }

    if (profile.slices.empty()) {
        profile.isValid = false;
        profile.statusMessage = "GDodc'd: no time slices generated.";
        return profile;
    }

    // 11. UNBALANCED: Gameplay that spikes in difficulty in random sections of the level
    std::vector<double> nonZeroDemands;
    nonZeroDemands.reserve(profile.slices.size());
    for (const auto& s : profile.slices) {
        if (s.sliceDemand > 0.25) nonZeroDemands.push_back(s.sliceDemand);
    }
    double medianDemand = 0.0;
    if (!nonZeroDemands.empty()) {
        std::sort(nonZeroDemands.begin(), nonZeroDemands.end());
        medianDemand = nonZeroDemands[nonZeroDemands.size() / 2];
    }

    auto& unbalGraph = profile.skillsetScores[static_cast<size_t>(SkillsetId::Unbalanced)].sliceGraph;
    unbalGraph.resize(profile.slices.size(), 0.0);
    for (size_t i = 0; i < profile.slices.size(); ++i) {
        const double d = profile.slices[i].sliceDemand;
        if (medianDemand > 0.5 && d > medianDemand * 1.65) {
            const double spikeExcess = (d - medianDemand * 1.45) * 2.1;
            unbalGraph[i] = spikeExcess;
            profile.slices[i].unbalancedDemand = spikeExcess;
        }
    }

    // Store active playtime on gamemode bars
    for (size_t m = 0; m < modeActiveSec.size(); ++m) {
        const SkillsetId gmId = gamemodeToSkillset(static_cast<hitboarder::Gamemode>(m));
        profile.skillsetScores[static_cast<size_t>(gmId)].activeTimeSec = modeActiveSec[m];
    }

    // Compute each skillset's & gamemode's score by aggregating its own graph
    for (size_t i = 0; i < kSkillsetCount; ++i) {
        const auto id = static_cast<SkillsetId>(i);
        if (id == SkillsetId::Overall || id == SkillsetId::Memory) {
            profile.skillsetScores[i].score = 0.0;
            continue;
        }
        profile.skillsetScores[i].score = aggregateSkillsetGraph(profile.skillsetScores[i].sliceGraph);
    }

    // Average active skillset graphs & scores to get GDodc'd! (OD)
    double activeSkillScoreSum = 0.0;
    uint32_t activeSkillScoreCount = 0;
    for (size_t i = 0; i < kSkillsetCount; ++i) {
        const auto id = static_cast<SkillsetId>(i);
        if (id == SkillsetId::Overall || id == SkillsetId::Memory || isGamemodeSkillset(id)) {
            continue;
        }
        const double sc = profile.skillsetScores[i].score;
        if (sc > 0.35) {
            activeSkillScoreSum += sc;
            activeSkillScoreCount++;
        }
    }

    const double averagedSkillScore = (activeSkillScoreCount > 0)
        ? (activeSkillScoreSum / static_cast<double>(activeSkillScoreCount))
        : 0.0;
    const double overallGraphAgg = aggregateSkillsetGraph(
        profile.skillsetScores[static_cast<size_t>(SkillsetId::Overall)].sliceGraph
    );

    profile.overallDemand = 0.55 * averagedSkillScore + 0.45 * overallGraphAgg;
    profile.skillsetScores[static_cast<size_t>(SkillsetId::Overall)].score = profile.overallDemand;

    computeStyleSkillsets(hitboarderSummary, memoryReport, options, profile);

    profile.isValid = true;
    profile.statusMessage = "GDodc'd per-skillset graphs evaluated.";
    return profile;
}

void GDodcdAnalyzer::computeStyleSkillsets(
    const hitboarder::HitboarderSummary& /*summary*/,
    const memory::MemoryReport& /*memoryReport*/,
    const GDodcdOptions& /*options*/,
    GDodcdProfile& profile
) {
    // Select Main & Secondary Skillset strictly from true skillsets (never gamemodes or Memory)
    SkillsetId bestId = SkillsetId::Timings;
    double bestScore = -1.0;

    SkillsetId secondId = SkillsetId::FastPaced;
    double secondScore = -1.0;

    for (size_t i = 0; i < kSkillsetCount; ++i) {
        const auto id = static_cast<SkillsetId>(i);
        if (id == SkillsetId::Overall || id == SkillsetId::Memory || isGamemodeSkillset(id)) {
            continue;
        }
        const double sc = profile.skillsetScores[i].score;
        if (sc > bestScore) {
            secondId = bestId;
            secondScore = bestScore;
            bestId = id;
            bestScore = sc;
        } else if (sc > secondScore) {
            secondId = id;
            secondScore = sc;
        }
    }

    profile.mainSkillset = (bestScore > 0.1) ? bestId : SkillsetId::Flow;
    if (secondScore > 0.5 && secondId != profile.mainSkillset) {
        profile.hasSecondarySkillset = true;
        profile.secondarySkillset = secondId;
    } else {
        profile.hasSecondarySkillset = false;
    }
}

} // namespace geodan::gdodcd
