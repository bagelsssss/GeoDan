#pragma once

#include "DanTypes.hpp"

namespace geodan::dan {

class DanAnalyzer {
public:
    // Computes the calibrated Dan score [1.00, 100.00], tier (01_1..20_kappa),
    // sub-stage (_mm.._pp), and badge asset filename independently of GDodc'd.
    [[nodiscard]] static DanResult analyze(
        const hitboarder::HitboarderSummary& hitboarderSummary,
        const memory::MemoryReport& memoryReport,
        const DanCalibrationCurve& curve = {}
    );

    // Maps a numeric Dan score [1.00, 100.00] directly to tier, sub-stage, label, and PNG filename.
    static void mapScoreToBadge(double score, DanResult& outResult);

private:
    static double mapRawStrainToDanScale(
        double rawDifficulty,
        const DanCalibrationCurve& curve
    ) noexcept;
};

} // namespace geodan::dan
