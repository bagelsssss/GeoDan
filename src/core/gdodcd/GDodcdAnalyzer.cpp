#include "GDodcdAnalyzer.hpp"

#include <algorithm>
#include <cmath>

namespace geodan::gdodcd {

namespace {

constexpr double kSliceWindowSec = 2.0;
constexpr double kSliceStepSec = 0.5;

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

} // namespace

LengthTag GDodcdAnalyzer::classifyLength(double durationSec) noexcept {
    if (durationSec < 30.0)  return LengthTag::Short;
    if (durationSec < 60.0)  return LengthTag::Medium;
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
    const double mean = sum / static_cast<double>(values.size());
    return std::pow(mean, 1.0 / p);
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
    const double totalDuration = std::max(kSliceWindowSec, simEndSec);
    profile.lengthTag = classifyLength(hitboarderSummary.metadata.estimatedDurationSec);

    std::array<std::vector<double>, kSkillsetCount> skillsetBuckets;
    std::vector<double> allSliceDemands;

    uint32_t sliceIdx = 0;
    for (double tStart = 0.0; tStart < totalDuration; tStart += kSliceStepSec) {
        const double tEnd = tStart + kSliceWindowSec;

        double sumSpeedMult = 0.0;
        uint32_t sampleCount = 0;
        uint32_t modeSwitches = 0;
        bool sliceHasDual = false;
        bool sliceHasMirror = false;
        std::array<uint32_t, 10> modeTicks{};
        hitboarder::Gamemode prevMode = hitboarder::Gamemode::Unknown;

        for (const auto& st : mainPath.timeline) {
            if (st.timeSec < tStart) continue;
            if (st.timeSec > tEnd) break;

            sampleCount++;
            sumSpeedMult += hitboarder::speedMultiplier(st.speed);
            if (st.isDual) sliceHasDual = true;
            if (st.isMirrored) sliceHasMirror = true;

            const size_t mIdx = static_cast<size_t>(st.gamemode);
            if (mIdx < modeTicks.size()) {
                modeTicks[mIdx]++;
            }
            if (prevMode != hitboarder::Gamemode::Unknown && st.gamemode != prevMode) {
                modeSwitches++;
            }
            prevMode = st.gamemode;
        }

        double peakSliceCps = 0.0;
        double peakTimingPressure = 0.0;
        double peakHazardProximity = 0.0;
        uint32_t clicksInSlice = 0;

        for (const auto& win : mainPath.inputWindows) {
            if (win.timeSec < tStart) continue;
            if (win.timeSec > tEnd) break;

            clicksInSlice++;
            peakSliceCps = std::max(peakSliceCps, win.rollingCps);

            // Normalized timing pressure on the same 0..35+ scale as OD
            const double clampedMs = std::clamp(win.windowDurationMs, 22.0, 150.0);
            const double timingPressure = 135.0 / clampedMs;
            peakTimingPressure = std::max(peakTimingPressure, timingPressure);

            if (win.nearestHazardDist < 42.0) {
                const double prox = (42.0 - win.nearestHazardDist) / 7.5;
                peakHazardProximity = std::max(peakHazardProximity, prox);
            }
        }

        const double avgSpeed = (sampleCount > 0)
            ? (sumSpeedMult / static_cast<double>(sampleCount))
            : 1.0;

        double memStrain = 0.0;
        if (sliceIdx < memoryReport.slices.size()) {
            memStrain = memoryReport.slices[sliceIdx].memoryStrain;
        }

        // Commensurate MinaCalc-style channel ratings (all live on the same OD scale)
        const double cpsDemand = (peakSliceCps * 1.15 * avgSpeed) + (static_cast<double>(clicksInSlice) * 0.42);
        const double timingDemand = (peakTimingPressure * 0.92 * std::sqrt(avgSpeed)) + (peakHazardProximity * 0.75);
        const double speedDemand = std::max(0.0, (avgSpeed - 0.85) * 9.5) + (cpsDemand * 0.45 * avgSpeed);
        const double flowDemand = (modeSwitches >= 1 && clicksInSlice >= 2)
            ? (static_cast<double>(modeSwitches) * 2.1 + cpsDemand * 0.55 * avgSpeed)
            : (cpsDemand * 0.48 + timingDemand * 0.25);
        const double memoryDemand = memStrain * 14.5;

        // Slice composite rating driven by peak active skillsets (just like MinaCalc MSD)
        const double maxChannel = std::max({timingDemand, cpsDemand, speedDemand, flowDemand, memoryDemand});
        const double meanChannel = (timingDemand + cpsDemand + speedDemand + flowDemand) * 0.25;
        const double sliceDemand =
            (0.62 * maxChannel + 0.38 * meanChannel) +
            (sliceHasDual ? 1.35 : 0.0) +
            (memoryDemand * 0.15);

        hitboarder::Gamemode domMode = hitboarder::Gamemode::Cube;
        uint32_t bestModeTicks = 0;
        for (size_t m = 0; m < modeTicks.size(); ++m) {
            if (modeTicks[m] > bestModeTicks) {
                bestModeTicks = modeTicks[m];
                domMode = static_cast<hitboarder::Gamemode>(m);
            }
        }

        profile.slices.push_back(DemandSlice{
            .sliceIndex = sliceIdx++,
            .startTimeSec = tStart,
            .endTimeSec = tEnd,
            .sliceDemand = sliceDemand,
            .timingDemand = timingDemand,
            .cpsDemand = cpsDemand,
            .speedDemand = speedDemand,
            .flowDemand = flowDemand,
            .memoryDemand = memoryDemand,
            .dominantMode = domMode,
            .hasDual = sliceHasDual
        });
        allSliceDemands.push_back(sliceDemand);

        skillsetBuckets[static_cast<size_t>(SkillsetId::Timings)].push_back(timingDemand);
        skillsetBuckets[static_cast<size_t>(SkillsetId::HighCPS)].push_back(cpsDemand);
        skillsetBuckets[static_cast<size_t>(SkillsetId::Chokepoints)].push_back(sliceDemand * 1.06);
        skillsetBuckets[static_cast<size_t>(SkillsetId::FastPaced)].push_back(speedDemand);
        skillsetBuckets[static_cast<size_t>(SkillsetId::Flow)].push_back(flowDemand);
        skillsetBuckets[static_cast<size_t>(SkillsetId::Memory)].push_back(memoryDemand);

        const double progressRatio = (tStart + 0.5 * kSliceWindowSec) / totalDuration;
        double nerveWeight = (progressRatio >= 0.70) ? 1.08 : 0.82;
        if (profile.lengthTag >= LengthTag::Long && progressRatio >= 0.70) {
            nerveWeight *= (1.0 + 0.06 * static_cast<double>(profile.lengthTag));
        }
        skillsetBuckets[static_cast<size_t>(SkillsetId::NerveControl)].push_back(sliceDemand * nerveWeight);

        const SkillsetId modeSkill = gamemodeToSkillset(domMode);
        skillsetBuckets[static_cast<size_t>(modeSkill)].push_back(sliceDemand);
        profile.skillsetScores[static_cast<size_t>(modeSkill)].activeTimeSec += kSliceStepSec;

        if (sliceHasDual) {
            skillsetBuckets[static_cast<size_t>(SkillsetId::Duals)].push_back(sliceDemand * 1.02);
            profile.skillsetScores[static_cast<size_t>(SkillsetId::Duals)].activeTimeSec += kSliceStepSec;
        }
        if (sliceHasMirror) {
            skillsetBuckets[static_cast<size_t>(SkillsetId::Mirror)].push_back(sliceDemand * 1.05);
            profile.skillsetScores[static_cast<size_t>(SkillsetId::Mirror)].activeTimeSec += kSliceStepSec;
        }
    }

    // Unified power-mean exponents (p = 3.0..3.8) so all skillsets stay tightly coupled to OD
    for (size_t i = 1; i < kSkillsetCount; ++i) {
        const auto id = static_cast<SkillsetId>(i);
        double p = 3.2;
        switch (id) {
            case SkillsetId::Timings:
            case SkillsetId::HighCPS:
            case SkillsetId::Chokepoints:
                p = 3.8;
                break;
            case SkillsetId::Flow:
            case SkillsetId::NerveControl:
            case SkillsetId::Memory:
                p = 2.8;
                break;
            default:
                p = 3.2;
                break;
        }
        profile.skillsetScores[i].score = powerMean(skillsetBuckets[i], p);
    }

    profile.overallDemand = powerMean(allSliceDemands, 3.5);
    profile.skillsetScores[static_cast<size_t>(SkillsetId::Overall)].score = profile.overallDemand;

    computeStyleSkillsets(hitboarderSummary, memoryReport, options, profile);

    SkillsetId bestId = SkillsetId::Overall;
    double bestScore = 0.0;
    SkillsetId secondId = SkillsetId::Overall;
    double secondScore = 0.0;
    double activeSkillSum = 0.0;
    uint32_t activeSkillCount = 0;

    for (size_t i = 1; i < kSkillsetCount; ++i) {
        const double sc = profile.skillsetScores[i].score;
        if (sc > 0.1) {
            activeSkillSum += sc;
            activeSkillCount++;
        }
        if (sc > bestScore) {
            secondScore = bestScore;
            secondId = bestId;
            bestScore = sc;
            bestId = static_cast<SkillsetId>(i);
        } else if (sc > secondScore) {
            secondScore = sc;
            secondId = static_cast<SkillsetId>(i);
        }
    }

    const double meanActive = (activeSkillCount > 0)
        ? (activeSkillSum / static_cast<double>(activeSkillCount))
        : 0.0;

    if (activeSkillCount >= 4 && bestScore > 0.0 && bestScore <= meanActive * 1.08) {
        profile.mainSkillset = SkillsetId::Overall;
        profile.hasSecondarySkillset = false;
    } else {
        profile.mainSkillset = bestId;
        if (secondScore > 0.0 && secondScore >= bestScore * 0.88) {
            profile.hasSecondarySkillset = true;
            profile.secondarySkillset = secondId;
        }
    }

    profile.isValid = true;
    profile.statusMessage = "GDodc'd 27-skillset profile generated.";
    return profile;
}

void GDodcdAnalyzer::computeStyleSkillsets(
    const hitboarder::HitboarderSummary& summary,
    const memory::MemoryReport& memoryReport,
    const GDodcdOptions& options,
    GDodcdProfile& profile
) {
    const auto& mainPath = memoryReport.mainIntendedPath;

    if (summary.metadata.startsTwoPlayer) {
        profile.skillsetScores[static_cast<size_t>(SkillsetId::TwoPlayer)].score = profile.overallDemand * 1.12;
    }

    size_t slowTicks = 0;
    size_t waveHighCpsTicks = 0;
    for (const auto& st : mainPath.timeline) {
        if (st.speed == hitboarder::SpeedTier::Slow0_5x ||
            st.speed == hitboarder::SpeedTier::Normal1x) {
            slowTicks++;
        }
        if (st.gamemode == hitboarder::Gamemode::Wave &&
            (st.speed == hitboarder::SpeedTier::Faster3x || st.speed == hitboarder::SpeedTier::Fastest4x)) {
            waveHighCpsTicks++;
        }
    }

    if (!mainPath.timeline.empty()) {
        const double totalTicks = static_cast<double>(mainPath.timeline.size());
        if (static_cast<double>(slowTicks) / totalTicks >= 0.65 &&
            profile.skillsetScores[static_cast<size_t>(SkillsetId::FastPaced)].score < profile.overallDemand * 1.05) {
            profile.skillsetScores[static_cast<size_t>(SkillsetId::SlowPaced)].score =
                profile.skillsetScores[static_cast<size_t>(SkillsetId::Timings)].score * 0.96;
        }
        if (static_cast<double>(waveHighCpsTicks) / totalTicks >= 0.20 &&
            summary.metadata.triggerCount >= 15) {
            profile.skillsetScores[static_cast<size_t>(SkillsetId::Circles)].score =
                std::max(profile.overallDemand * 1.04, profile.skillsetScores[static_cast<size_t>(SkillsetId::Wave)].score * 1.06);
        }
    }

    if (profile.slices.size() >= 4) {
        std::vector<double> sortedDemands;
        sortedDemands.reserve(profile.slices.size());
        for (const auto& s : profile.slices) {
            sortedDemands.push_back(s.sliceDemand);
        }
        std::sort(sortedDemands.begin(), sortedDemands.end());
        const double median = sortedDemands[sortedDemands.size() / 2];
        const double p90 = sortedDemands[(sortedDemands.size() * 9) / 10];
        if (median > 0.5 && p90 >= median * 1.85) {
            profile.skillsetScores[static_cast<size_t>(SkillsetId::Unbalanced)].score =
                std::min(p90, profile.overallDemand * 1.14);
        }
    }

    if (memoryReport.overallMemoryStrain >= 0.12 && memoryReport.overallMemoryStrain < 0.35) {
        profile.skillsetScores[static_cast<size_t>(SkillsetId::Learny)].score =
            std::max(profile.overallDemand * 0.95, memoryReport.overallMemoryStrain * 16.0);
    }

    if (summary.metadata.triggerCount >= 40 && summary.metadata.totalObjectCount > 0) {
        const double triggerRatio = static_cast<double>(summary.metadata.triggerCount) /
                                    static_cast<double>(summary.metadata.totalObjectCount);
        if (triggerRatio >= 0.25) {
            profile.skillsetScores[static_cast<size_t>(SkillsetId::Gimmicky)].score =
                profile.overallDemand * 0.98;
        }
        if (triggerRatio >= 0.45 && summary.metadata.triggerCount >= 120) {
            profile.skillsetScores[static_cast<size_t>(SkillsetId::Bossfight)].score =
                profile.overallDemand * 1.02;
        }
    }

    if (!options.audioBeatTimestampsSec.empty() && mainPath.inputWindows.size() >= 6) {
        uint32_t syncedClicks = 0;
        for (const auto& win : mainPath.inputWindows) {
            auto it = std::lower_bound(
                options.audioBeatTimestampsSec.begin(),
                options.audioBeatTimestampsSec.end(),
                win.timeSec
            );
            double minDelta = 1e9;
            if (it != options.audioBeatTimestampsSec.end()) {
                minDelta = std::min(minDelta, std::abs(*it - win.timeSec));
            }
            if (it != options.audioBeatTimestampsSec.begin()) {
                minDelta = std::min(minDelta, std::abs(*(it - 1) - win.timeSec));
            }
            if (minDelta <= 0.045) {
                syncedClicks++;
            }
        }
        const double syncRatio = static_cast<double>(syncedClicks) /
                                 static_cast<double>(mainPath.inputWindows.size());
        if (syncRatio >= 0.65) {
            profile.skillsetScores[static_cast<size_t>(SkillsetId::Clicksync)].score =
                profile.overallDemand * (0.85 + 0.25 * syncRatio);
        }
    }
}

} // namespace geodan::gdodcd
