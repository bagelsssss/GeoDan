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

    // 20.80 - 100.00 maps to 20_kappa_pp (Kappa High ceiling & hard cap)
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
    if (rawDifficulty <= curve.baseAnchorRaw) {
        return 1.00;
    }

    // Segment 1: 1st Dan Low (1.00) -> 10th Dan High (10.90) (linear-progressive ladder)
    if (rawDifficulty <= curve.tenthDanAnchorRaw) {
        const double t = (rawDifficulty - curve.baseAnchorRaw) /
                         std::max(1e-6, curve.tenthDanAnchorRaw - curve.baseAnchorRaw);
        return 1.00 + t * 9.90;
    }

    // Segment 2: 10th Dan High (10.90) -> 20_kappa_mm (20.00) (non-linear Greek Dan climb)
    if (rawDifficulty <= curve.kappaLowAnchorRaw) {
        const double t = (rawDifficulty - curve.tenthDanAnchorRaw) /
                         std::max(1e-6, curve.kappaLowAnchorRaw - curve.tenthDanAnchorRaw);
        return 10.90 + std::pow(t, 0.85) * 9.10;
    }

    // Segment 3: 20_kappa_mm (20.00) -> 100.00 hard cap (logarithmic extreme/ILL ceiling)
    const double excess = rawDifficulty - curve.kappaLowAnchorRaw;
    const double span = std::max(1e-6, curve.ceilingCapAnchorRaw - curve.kappaLowAnchorRaw);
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
    const double totalDuration = std::max(kSliceWindowSec, hitboarderSummary.metadata.estimatedDurationSec);

    std::vector<double> sliceDifficulties;
    uint32_t sliceIdx = 0;

    for (double tStart = 0.0; tStart < totalDuration; tStart += kSliceStepSec) {
        const double tEnd = tStart + kSliceWindowSec;

        double sumSpeed = 0.0;
        uint32_t sampleCount = 0;
        bool hasDual = false;
        uint32_t tightModeSwitches = 0;
        hitboarder::Gamemode prevMode = hitboarder::Gamemode::Unknown;

        for (const auto& st : mainPath.timeline) {
            if (st.timeSec < tStart) continue;
            if (st.timeSec > tEnd) break;

            sampleCount++;
            sumSpeed += hitboarder::speedMultiplier(st.speed);
            if (st.isDual) hasDual = true;
            if (prevMode != hitboarder::Gamemode::Unknown && st.gamemode != prevMode) {
                tightModeSwitches++;
            }
            prevMode = st.gamemode;
        }

        double maxSliceCps = 0.0;
        double sumTimingInverse = 0.0;
        double maxHazardTightness = 0.0;
        uint32_t clickCount = 0;

        for (const auto& win : mainPath.inputWindows) {
            if (win.timeSec < tStart) continue;
            if (win.timeSec > tEnd) break;

            clickCount++;
            maxSliceCps = std::max(maxSliceCps, win.rollingCps);

            const double ms = std::clamp(win.windowDurationMs, 4.167, 100.0);
            sumTimingInverse += (100.0 / ms);

            if (win.nearestHazardDist < 40.0) {
                maxHazardTightness = std::max(maxHazardTightness, (40.0 - win.nearestHazardDist) / 2.5);
            }
        }

        const double avgSpeed = (sampleCount > 0) ? (sumSpeed / static_cast<double>(sampleCount)) : 1.0;
        const double memFactor = (sliceIdx < memoryReport.slices.size())
            ? (memoryReport.slices[sliceIdx].memoryStrain * 14.0)
            : 0.0;

        // Direct mechanical & sightread difficulty for this 2.0s window
        const double rawSlice =
            (sumTimingInverse * 0.65) +
            (maxSliceCps * 1.40 * avgSpeed) +
            (maxHazardTightness * 1.15) +
            (static_cast<double>(tightModeSwitches) * 2.2) +
            (hasDual ? 4.0 : 0.0) +
            memFactor;

        sliceDifficulties.push_back(rawSlice);
        sliceIdx++;
    }

    if (sliceDifficulties.empty()) {
        result.isValid = false;
        result.statusMessage = "DanAnalyzer: no slices evaluated.";
        mapScoreToBadge(1.00, result);
        return result;
    }

    // Balance sustained level difficulty against peak section difficulty
    // so a single isolated spike does not artificially max out the Dan tier.
    std::sort(sliceDifficulties.begin(), sliceDifficulties.end());

    double sumSq = 0.0;
    for (double d : sliceDifficulties) {
        sumSq += d * d;
    }
    const double sustainedRms = std::sqrt(sumSq / static_cast<double>(sliceDifficulties.size()));

    // Top 20% section average represents peak passable difficulty without single-click bias
    const size_t topStartIdx = (sliceDifficulties.size() * 4) / 5;
    double topSum = 0.0;
    size_t topCount = 0;
    for (size_t i = topStartIdx; i < sliceDifficulties.size(); ++i) {
        topSum += sliceDifficulties[i];
        topCount++;
    }
    const double peakSectionAvg = (topCount > 0) ? (topSum / static_cast<double>(topCount)) : sustainedRms;

    // Slight endurance factor for long levels (> 60s)
    const double enduranceMult = 1.0 + std::clamp((totalDuration - 60.0) / 600.0, 0.0, 0.15);
    const double combinedRaw = (0.55 * sustainedRms + 0.45 * peakSectionAvg) * enduranceMult;

    result.sustainedRating = sustainedRms;
    result.peakSectionRating = peakSectionAvg;

    const double danScore = mapRawStrainToDanScale(combinedRaw, curve);
    mapScoreToBadge(danScore, result);

    result.isValid = true;
    result.statusMessage = "Dan rating calculated independently.";
    return result;
}

} // namespace geodan::dan
