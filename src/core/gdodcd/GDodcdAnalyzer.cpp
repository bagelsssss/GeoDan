#include "GDodcdAnalyzer.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>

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
    const double totalDuration = std::max(kSliceWindowSec, hitboarderSummary.metadata.estimatedDurationSec);
    profile.lengthTag = classifyLength(hitboarderSummary.metadata.estimatedDurationSec);

    // Buckets for length-normalized power-mean aggregation
    std::array<std::vector<double>, kSkillsetCount> skillsetBuckets;
    std::vector<double> allSliceDemands;

    uint32_t sliceIdx = 0;
    for (double tStart = 0.0; tStart < totalDuration; tStart += kSliceStepSec) {
        const double tEnd = tStart + kSliceWindowSec;

        // Collect timeline samples within [tStart, tEnd]
        double sumHazardStrain = 0.0;
        double sumSpeedMult = 0.0;
        uint32_t sampleCount = 0;
        uint32_t modeSwitches = 0;
        bool sliceHasDual = false;
        std::array<uint32_t, 10> modeTicks{};
        hitboarder::Gamemode prevMode = hitboarder::Gamemode::Unknown;

        for (const auto& st : mainPath.timeline) {
            if (st.timeSec < tStart) continue;
            if (st.timeSec > tEnd) break;

            sampleCount++;
            sumSpeedMult += hitboarder::speedMultiplier(st.speed);
            if (st.isDual) sliceHasDual = true;

            const size_t mIdx = static_cast<size_t>(st.gamemode);
            if (mIdx < modeTicks.size()) {
                modeTicks[mIdx]++;
            }
            if (prevMode != hitboarder::Gamemode::Unknown && st.gamemode != prevMode) {
                modeSwitches++;
            }
            prevMode = st.gamemode;
        }

        // Collect input windows inside [tStart, tEnd]
        double peakSliceCps = 0.0;
        double peakTimingPressure = 0.0;
        double peakHazardProximity = 0.0;
        uint32_t clicksInSlice = 0;

        for (const auto& win : mainPath.inputWindows) {
            if (win.timeSec < tStart) continue;
            if (win.timeSec > tEnd) break;

            clicksInSlice++;
            peakSliceCps = std::max(peakSliceCps, win.rollingCps);

            // Tighter windowDurationMs -> higher timing strain (4.167ms = 1 frame @ 240Hz)
            const double clampedMs = std::clamp(win.windowDurationMs, 4.167, 100.0);
            const double timingPressure = (100.0 / clampedMs); // 1.0 at 100ms up to 24.0 at 1 frame
            peakTimingPressure = std::max(peakTimingPressure, timingPressure);

            if (win.nearestHazardDist < 45.0) {
                const double prox = (45.0 - win.nearestHazardDist) / 3.0;
                peakHazardProximity = std::max(peakHazardProximity, prox);
            }
        }

        const double avgSpeed = (sampleCount > 0)
            ? (sumSpeedMult / static_cast<double>(sampleCount))
            : 1.0;

        // Look up aligned memory strain for this slice index
        double memStrain = 0.0;
        if (sliceIdx < memoryReport.slices.size()) {
            memStrain = memoryReport.slices[sliceIdx].memoryStrain;
        }

        // Compute component demands (MinaCalc-like open-ended scale ~5 to 40+)
        const double cpsDemand = (peakSliceCps * 1.45) + (static_cast<double>(clicksInSlice) * 0.65);
        const double timingDemand = (peakTimingPressure * 1.35) + (peakHazardProximity * 0.90);
        const double speedDemand = std::max(0.0, (avgSpeed - 0.80) * 22.0) + (cpsDemand * 0.35 * avgSpeed);
        const double flowDemand = (modeSwitches >= 1 && clicksInSlice >= 2)
            ? (static_cast<double>(modeSwitches) * 4.5 + cpsDemand * 0.65 * avgSpeed)
            : (cpsDemand * 0.30);
        const double memoryDemand = memStrain * 28.0;

        const double sliceDemand =
            0.34 * timingDemand +
            0.28 * cpsDemand +
            0.16 * speedDemand +
            0.12 * flowDemand +
            0.10 * memoryDemand +
            (sliceHasDual ? 3.5 : 0.0);

        // Identify dominant gamemode in this slice
        hitboarder::Gamemode domMode = hitboarder::Gamemode::Cube;
        uint32_t bestModeTicks = 0;
        for (size_t m = 0; m < modeTicks.size(); ++m) {
            if (modeTicks[m] > bestModeTicks) {
                bestModeTicks = modeTicks[m];
                domMode = static_cast<hitboarder::Gamemode>(m);
            }
        }

        DemandSlice ds{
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
        };
        profile.slices.push_back(ds);
        allSliceDemands.push_back(sliceDemand);

        // Route slice demand into active quantitative buckets
        skillsetBuckets[static_cast<size_t>(SkillsetId::Timings)].push_back(timingDemand);
        skillsetBuckets[static_cast<size_t>(SkillsetId::HighCPS)].push_back(cpsDemand);
        skillsetBuckets[static_cast<size_t>(SkillsetId::Chokepoints)].push_back(sliceDemand);
        skillsetBuckets[static_cast<size_t>(SkillsetId::FastPaced)].push_back(speedDemand);
        skillsetBuckets[static_cast<size_t>(SkillsetId::Flow)].push_back(flowDemand);
        skillsetBuckets[static_cast<size_t>(SkillsetId::Memory)].push_back(memoryDemand);

        // Nerve Control scales up in the final 25% of Long+ levels
        const double progressRatio = (tStart + 0.5 * kSliceWindowSec) / totalDuration;
        double nerveWeight = (progressRatio >= 0.75) ? 1.25 : 0.55;
        if (profile.lengthTag >= LengthTag::Long && progressRatio >= 0.75) {
            const double lengthBonus = 1.0 + 0.15 * static_cast<double>(profile.lengthTag);
            nerveWeight *= lengthBonus;
        }
        skillsetBuckets[static_cast<size_t>(SkillsetId::NerveControl)].push_back(sliceDemand * nerveWeight);

        // Route into active Gamemode bucket(s)
        const SkillsetId modeSkill = gamemodeToSkillset(domMode);
        skillsetBuckets[static_cast<size_t>(modeSkill)].push_back(sliceDemand);
        profile.skillsetScores[static_cast<size_t>(modeSkill)].activeTimeSec += kSliceStepSec;

        if (sliceHasDual) {
            skillsetBuckets[static_cast<size_t>(SkillsetId::Duals)].push_back(sliceDemand * 1.15);
            profile.skillsetScores[static_cast<size_t>(SkillsetId::Duals)].activeTimeSec += kSliceStepSec;
        }
    }

    // Aggregate each skillset using length-normalized power means
    for (size_t i = 1; i < kSkillsetCount; ++i) {
        const auto id = static_cast<SkillsetId>(i);
        double p = 2.5;
        switch (id) {
            case SkillsetId::Timings:
            case SkillsetId::HighCPS:
            case SkillsetId::Chokepoints:
                p = 5.0; // Burst/spike exponent
                break;
            case SkillsetId::Flow:
            case SkillsetId::NerveControl:
            case SkillsetId::Memory:
                p = 2.0; // Endurance/consistency exponent
                break;
            default:
                p = 3.0; // Gamemode power mean
                break;
        }
        profile.skillsetScores[i].score = powerMean(skillsetBuckets[i], p);
    }

    // Overall Demand ("Overall Difficulty" in UI) uses length-normalized p=3.5 across all slices
    profile.overallDemand = powerMean(allSliceDemands, 3.5);
    profile.skillsetScores[static_cast<size_t>(SkillsetId::Overall)].score = profile.overallDemand;

    // Pick Main & Secondary Skillset (comparing all non-Overall skillsets)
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

    // If multiple skillsets are closely balanced within 12% of the mean, pick "Overall"
    const double meanActive = (activeSkillCount > 0)
        ? (activeSkillSum / static_cast<double>(activeSkillCount))
        : 0.0;

    if (activeSkillCount >= 4 && bestScore > 0.0 && bestScore <= meanActive * 1.12) {
        profile.mainSkillset = SkillsetId::Overall;
        profile.hasSecondarySkillset = false;
    } else {
        profile.mainSkillset = bestId;
        if (secondScore > 0.0 && secondScore >= bestScore * 0.85) {
            profile.hasSecondarySkillset = true;
            profile.secondarySkillset = secondId;
        }
    }

    detectStyleTags(hitboarderSummary, memoryReport, options, profile);

    profile.isValid = true;
    profile.statusMessage = "GDodc'd skillset and demand profile generated.";
    return profile;
}

void GDodcdAnalyzer::detectStyleTags(
    const hitboarder::HitboarderSummary& summary,
    const memory::MemoryReport& memoryReport,
    const GDodcdOptions& options,
    GDodcdProfile& profile
) {
    const auto& mainPath = memoryReport.mainIntendedPath;

    // 1. Slow-Paced: majority of timeline at 0.5x or 1x speed
    size_t slowTicks = 0;
    size_t mirrorTicks = 0;
    size_t waveHighCpsTicks = 0;

    for (const auto& st : mainPath.timeline) {
        if (st.speed == hitboarder::SpeedTier::Slow0_5x ||
            st.speed == hitboarder::SpeedTier::Normal1x) {
            slowTicks++;
        }
        if (st.isMirrored) {
            mirrorTicks++;
        }
        if (st.gamemode == hitboarder::Gamemode::Wave &&
            (st.speed == hitboarder::SpeedTier::Faster3x || st.speed == hitboarder::SpeedTier::Fastest4x)) {
            waveHighCpsTicks++;
        }
    }

    if (!mainPath.timeline.empty()) {
        const double totalTicks = static_cast<double>(mainPath.timeline.size());
        if (static_cast<double>(slowTicks) / totalTicks >= 0.65 &&
            profile.skillsetScores[static_cast<size_t>(SkillsetId::FastPaced)].score < 12.0) {
            profile.styleTags.push_back(StyleTag::SlowPaced);
        }
        if (static_cast<double>(mirrorTicks) / totalTicks >= 0.20) {
            profile.styleTags.push_back(StyleTag::Mirror);
        }
        // Circles: fast tight Wave section + high trigger/pulse density
        if (static_cast<double>(waveHighCpsTicks) / totalTicks >= 0.25 &&
            summary.metadata.triggerCount >= 15) {
            profile.styleTags.push_back(StyleTag::Circles);
        }
    }

    // 2. 2P (Two-Player Mode)
    if (summary.metadata.startsTwoPlayer) {
        profile.styleTags.push_back(StyleTag::TwoPlayer);
    }

    // 3. Unbalanced: huge gap between top 25% slices and median slice demand
    if (profile.slices.size() >= 4) {
        std::vector<double> sortedDemands;
        sortedDemands.reserve(profile.slices.size());
        for (const auto& s : profile.slices) {
            sortedDemands.push_back(s.sliceDemand);
        }
        std::sort(sortedDemands.begin(), sortedDemands.end());
        const double median = sortedDemands[sortedDemands.size() / 2];
        const double p90 = sortedDemands[(sortedDemands.size() * 9) / 10];
        if (median > 0.5 && p90 >= median * 2.2) {
            profile.styleTags.push_back(StyleTag::Unbalanced);
        }
    }

    // 4. Learny vs Memory (Learny = unintuitive sightread without fake walls/invisible traps)
    if (!memoryReport.isNonSightreadable &&
        memoryReport.overallMemoryStrain >= 0.15 &&
        memoryReport.overallMemoryStrain < 0.35) {
        profile.styleTags.push_back(StyleTag::Learny);
    }

    // 5. Gimmicky / Bossfight trigger heuristics
    if (summary.metadata.triggerCount >= 40 && summary.metadata.totalObjectCount > 0) {
        const double triggerRatio = static_cast<double>(summary.metadata.triggerCount) /
                                    static_cast<double>(summary.metadata.totalObjectCount);
        if (triggerRatio >= 0.25) {
            profile.styleTags.push_back(StyleTag::Gimmicky);
        }
    }

    // 6. Clicksync (only evaluated when local audio beat timestamps are provided)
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
            if (minDelta <= 0.045) { // Within 45ms of a song beat/onset
                syncedClicks++;
            }
        }
        const double syncRatio = static_cast<double>(syncedClicks) /
                                 static_cast<double>(mainPath.inputWindows.size());
        if (syncRatio >= 0.65) {
            profile.styleTags.push_back(StyleTag::Clicksync);
        }
    }
}

} // namespace geodan::gdodcd
