#include "DanAnalyzer.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace geodan::dan {

namespace {

constexpr double kSliceWindowSec = 2.0;
constexpr double kSliceStepSec = 0.5;

const char* tierBasePrefix(DanTier tier) noexcept {
    switch (tier) {
        case DanTier::Dan1:    return "01_1";
        case DanTier::Dan2:    return "02_2";
        case DanTier::Dan3:    return "03_3";
        case DanTier::Dan4:    return "04_4";
        case DanTier::Dan5:    return "05_5";
        case DanTier::Dan6:    return "06_6";
        case DanTier::Dan7:    return "07_7";
        case DanTier::Dan8:    return "08_8";
        case DanTier::Dan9:    return "09_9";
        case DanTier::Dan10:   return "10_10";
        case DanTier::Alpha:   return "11_alpha";
        case DanTier::Beta:    return "12_beta";
        case DanTier::Gamma:   return "13_gamma";
        case DanTier::Delta:   return "14_delta";
        case DanTier::Epsilon: return "15_epsilon";
        case DanTier::Zeta:    return "16_zeta";
        case DanTier::Eta:     return "17_eta";
        case DanTier::Theta:   return "18_theta";
        case DanTier::Iota:    return "19_iota";
        case DanTier::Kappa:   return "20_kappa";
    }
    return "01_1";
}

const char* tierHumanName(DanTier tier) noexcept {
    switch (tier) {
        case DanTier::Dan1:    return "1st Dan";
        case DanTier::Dan2:    return "2nd Dan";
        case DanTier::Dan3:    return "3rd Dan";
        case DanTier::Dan4:    return "4th Dan";
        case DanTier::Dan5:    return "5th Dan";
        case DanTier::Dan6:    return "6th Dan";
        case DanTier::Dan7:    return "7th Dan";
        case DanTier::Dan8:    return "8th Dan";
        case DanTier::Dan9:    return "9th Dan";
        case DanTier::Dan10:   return "10th Dan";
        case DanTier::Alpha:   return "Alpha";
        case DanTier::Beta:    return "Beta";
        case DanTier::Gamma:   return "Gamma";
        case DanTier::Delta:   return "Delta";
        case DanTier::Epsilon: return "Epsilon";
        case DanTier::Zeta:    return "Zeta";
        case DanTier::Eta:     return "Eta";
        case DanTier::Theta:   return "Theta";
        case DanTier::Iota:    return "Iota";
        case DanTier::Kappa:   return "Kappa";
    }
    return "1st Dan";
}

const char* subStageSuffix(DanSubStage sub) noexcept {
    switch (sub) {
        case DanSubStage::Low:     return "_mm";
        case DanSubStage::MidLow:  return "_m";
        case DanSubStage::Mid:     return "";
        case DanSubStage::MidHigh: return "_p";
        case DanSubStage::High:    return "_pp";
    }
    return "";
}

const char* subStageHumanName(DanSubStage sub) noexcept {
    switch (sub) {
        case DanSubStage::Low:     return "Low";
        case DanSubStage::MidLow:  return "Mid/Low";
        case DanSubStage::Mid:     return "Mid";
        case DanSubStage::MidHigh: return "Mid/High";
        case DanSubStage::High:    return "High";
    }
    return "Mid";
}

} // namespace

void DanAnalyzer::mapScoreToBadge(double score, DanResult& outResult) {
    const double clamped = std::clamp(score, 1.00, 100.00);
    outResult.danScore = clamped;

    if (clamped >= 20.80) {
        outResult.tier = DanTier::Kappa;
        outResult.subStage = DanSubStage::High;
        outResult.badgeAssetName = "20_kappa_pp";
        outResult.badgeFilename = "20_kappa_pp.png";
        outResult.displayLabel = "Kappa High";
        return;
    }

    const int tierInt = std::clamp(static_cast<int>(std::floor(clamped)), 1, 20);
    const double frac = clamped - static_cast<double>(tierInt);

    DanSubStage sub = DanSubStage::Mid;
    if (frac < 0.20) {
        sub = DanSubStage::Low;
    } else if (frac < 0.40) {
        sub = DanSubStage::MidLow;
    } else if (frac < 0.60) {
        sub = DanSubStage::Mid;
    } else if (frac < 0.80) {
        sub = DanSubStage::MidHigh;
    } else {
        sub = DanSubStage::High;
    }

    outResult.tier = static_cast<DanTier>(tierInt);
    outResult.subStage = sub;

    const std::string base = tierBasePrefix(outResult.tier);
    const std::string suffix = subStageSuffix(sub);
    outResult.badgeAssetName = base + suffix;
    outResult.badgeFilename = outResult.badgeAssetName + ".png";
    outResult.displayLabel = std::string(tierHumanName(outResult.tier)) + " " + subStageHumanName(sub);
}

double DanAnalyzer::mapRawStrainToDanScale(
    double rawDifficulty,
    const DanCalibrationCurve& curve
) noexcept {
    // Anchored on bounded channel-composite raw scale:
    // Stereo Madness (~4.35) -> ~1.18 (1st Dan Low)
    // Hexagon Force  (~6.80) -> ~4.55 (4th Dan Mid)
    // Dash           (~6.95) -> ~4.75 (4th Dan Mid/High)
    // Deadlocked     (~8.65) -> ~6.85 (6th Dan High)
    // 10th Dan / Extreme (~11.90) -> ~10.90 (10th Dan High)
    constexpr double kCalibratedBaseRaw   = 4.20;
    constexpr double kCalibratedTenthRaw  = 11.90;
    constexpr double kCalibratedKappaRaw  = 24.50;
    constexpr double kCalibratedCeilRaw   = 55.00;

    (void)curve;

    if (rawDifficulty <= kCalibratedBaseRaw) {
        return 1.00;
    }

    if (rawDifficulty <= kCalibratedTenthRaw) {
        const double t = (rawDifficulty - kCalibratedBaseRaw) /
                         (kCalibratedTenthRaw - kCalibratedBaseRaw);
        return 1.00 + t * 9.90;
    }

    if (rawDifficulty <= kCalibratedKappaRaw) {
        const double t = (rawDifficulty - kCalibratedTenthRaw) /
                         (kCalibratedKappaRaw - kCalibratedTenthRaw);
        return 10.90 + std::pow(t, 0.85) * 9.10;
    }

    const double excess = rawDifficulty - kCalibratedKappaRaw;
    const double span = kCalibratedCeilRaw - kCalibratedKappaRaw;
    const double logNorm = std::log1p(excess) / std::log1p(span);
    const double mapped = 20.00 + logNorm * 80.00;
    return std::clamp(mapped, 20.00, 100.00);
}

DanResult DanAnalyzer::analyze(
    const hitboarder::HitboarderSummary& hitboarderSummary,
    const memory::MemoryReport& memoryReport,
    const DanCalibrationCurve& curve
) {
    DanResult result;

    if (!memoryReport.isValid || memoryReport.mainIntendedPath.timeline.empty()) {
        result.isValid = false;
        result.statusMessage = "DanAnalyzer skipped: invalid MemoryReport or empty main path.";
        mapScoreToBadge(1.00, result);
        return result;
    }

    const auto& mainPath = memoryReport.mainIntendedPath;
    const double simEndSec = mainPath.timeline.back().timeSec;
    const double totalDuration = std::max(kSliceWindowSec, simEndSec);

    std::vector<double> sliceDifficulties;
    uint32_t sliceIdx = 0;

    for (double tStart = 0.0; tStart < totalDuration; tStart += kSliceStepSec) {
        const double tEnd = tStart + kSliceWindowSec;

        double sumSpeed = 0.0;
        uint32_t sampleCount = 0;
        bool hasDual = false;
        bool hasMirror = false;
        uint32_t modeSwitches = 0;
        hitboarder::Gamemode prevMode = hitboarder::Gamemode::Unknown;

        for (const auto& st : mainPath.timeline) {
            if (st.timeSec < tStart) continue;
            if (st.timeSec > tEnd) break;

            sampleCount++;
            sumSpeed += hitboarder::speedMultiplier(st.speed);
            if (st.isDual) hasDual = true;
            if (st.isMirrored) hasMirror = true;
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

            const double clampedMs = std::clamp(win.windowDurationMs, 22.0, 150.0);
            const double timingPressure = 135.0 / clampedMs;
            peakTimingPressure = std::max(peakTimingPressure, timingPressure);

            if (win.nearestHazardDist < 42.0) {
                const double prox = (42.0 - win.nearestHazardDist) / 7.5;
                peakHazardProximity = std::max(peakHazardProximity, prox);
            }
        }

        const double avgSpeed = (sampleCount > 0) ? (sumSpeed / static_cast<double>(sampleCount)) : 1.0;
        const double memStrain = (sliceIdx < memoryReport.slices.size())
            ? memoryReport.slices[sliceIdx].memoryStrain
            : 0.0;

        // Bounded channel demands (matching GDodc'd so multi-attribute sections don't additively explode)
        const double cpsDemand = (peakSliceCps * 1.12 * avgSpeed) + (static_cast<double>(clicksInSlice) * 0.38);
        const double timingDemand = (peakTimingPressure * 0.90 * std::sqrt(avgSpeed)) + (peakHazardProximity * 0.70);
        const double speedDemand = std::max(0.0, (avgSpeed - 0.85) * 9.0) + (cpsDemand * 0.42 * avgSpeed);
        const double flowDemand = (modeSwitches >= 1 && clicksInSlice >= 2)
            ? (static_cast<double>(modeSwitches) * 1.9 + cpsDemand * 0.50 * avgSpeed)
            : (cpsDemand * 0.45 + timingDemand * 0.25);
        const double memoryDemand = memStrain * 12.0;

        const double maxChannel = std::max({timingDemand, cpsDemand, speedDemand, flowDemand, memoryDemand});
        const double meanChannel = (timingDemand + cpsDemand + speedDemand + flowDemand) * 0.25;

        const double rawSlice =
            (0.60 * maxChannel + 0.40 * meanChannel) +
            (hasDual ? 1.15 : 0.0) +
            (hasMirror ? 0.35 : 0.0) +
            (memoryDemand * 0.12);

        sliceDifficulties.push_back(rawSlice);
        sliceIdx++;
    }

    if (sliceDifficulties.empty()) {
        result.isValid = false;
        result.statusMessage = "DanAnalyzer: no slices evaluated.";
        mapScoreToBadge(1.00, result);
        return result;
    }

    std::sort(sliceDifficulties.begin(), sliceDifficulties.end());

    // Power-mean (p = 3.5) + top-15% peak blend for true Dan consistency + chokepoint weighting
    double sumPow = 0.0;
    for (double d : sliceDifficulties) {
        sumPow += std::pow(std::max(0.0, d), 3.5);
    }
    const double sustainedRating = std::pow(sumPow / static_cast<double>(sliceDifficulties.size()), 1.0 / 3.5);

    const size_t topStartIdx = (sliceDifficulties.size() * 17) / 20;
    double topSum = 0.0;
    size_t topCount = 0;
    for (size_t i = topStartIdx; i < sliceDifficulties.size(); ++i) {
        topSum += sliceDifficulties[i];
        topCount++;
    }
    const double peakSectionAvg = (topCount > 0) ? (topSum / static_cast<double>(topCount)) : sustainedRating;

    const double enduranceMult = 1.0 + std::clamp((totalDuration - 60.0) / 600.0, 0.0, 0.12);
    const double combinedRaw = (0.55 * sustainedRating + 0.45 * peakSectionAvg) * enduranceMult;

    result.sustainedRating = sustainedRating;
    result.peakSectionRating = peakSectionAvg;

    const double danScore = mapRawStrainToDanScale(combinedRaw, curve);
    mapScoreToBadge(danScore, result);

    result.isValid = true;
    result.statusMessage = "Dan rating calculated independently.";
    return result;
}

} // namespace geodan::dan
