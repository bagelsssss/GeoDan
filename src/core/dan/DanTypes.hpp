#pragma once

#include "../hitboarder/HitboarderTypes.hpp"
#include "../memory/MemoryTypes.hpp"
#include <cstdint>
#include <string>

namespace geodan::dan {

enum class DanTier : uint8_t {
    Dan1 = 1,
    Dan2 = 2,
    Dan3 = 3,
    Dan4 = 4,
    Dan5 = 5,
    Dan6 = 6,
    Dan7 = 7,
    Dan8 = 8,
    Dan9 = 9,
    Dan10 = 10,
    Alpha = 11,
    Beta = 12,
    Gamma = 13,
    Delta = 14,
    Epsilon = 15,
    Zeta = 16,
    Eta = 17,
    Theta = 18,
    Iota = 19,
    Kappa = 20
};

enum class DanSubStage : uint8_t {
    Low = 0,        // .00 - .19 -> _mm
    MidLow = 1,     // .20 - .39 -> _m
    Mid = 2,        // .40 - .59 -> (no suffix)
    MidHigh = 3,    // .60 - .79 -> _p
    High = 4        // .80 - .99 -> _pp (also 20.80 - 100.00 for Kappa)
};

// Anchor calibration parameters for pinning benchmark GD levels to target Dan tiers
struct DanCalibrationCurve {
    double baseAnchorRaw = 2.0;         // Raw strain corresponding to 01_1_mm (1.00)
    double tenthDanAnchorRaw = 28.0;    // Raw strain corresponding to 10_10_pp (10.90)
    double kappaLowAnchorRaw = 62.0;    // Raw strain corresponding to 20_kappa_mm (20.00)
    double ceilingCapAnchorRaw = 140.0; // Raw strain corresponding to 100.00 hard cap
};

struct DanResult {
    bool isValid = false;
    std::string statusMessage;

    double danScore = 1.00;             // Clamped [1.00, 100.00]
    DanTier tier = DanTier::Dan1;
    DanSubStage subStage = DanSubStage::Low;

    std::string displayLabel;           // e.g., "1st Dan Low", "Alpha Mid/High", "Kappa High"
    std::string badgeAssetName;         // Exact PNG stem, e.g., "01_1_mm", "11_alpha_p", "20_kappa_pp"
    std::string badgeFilename;          // e.g., "20_kappa_pp.png"

    double sustainedRating = 0.0;
    double peakSectionRating = 0.0;
};

} // namespace geodan::dan
