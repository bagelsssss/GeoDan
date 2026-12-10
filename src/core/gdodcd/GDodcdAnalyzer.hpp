#pragma once

#include "GDodcdTypes.hpp"

namespace geodan::gdodcd {

class GDodcdAnalyzer {
public:
    // Computes uncapped MinaCalc-style Demand ("Overall Difficulty"), skillset graph bars,
    // main/secondary skillset badges, length tag, and style tags.
    // Strictly independent of DanAnalyzer.
    [[nodiscard]] static GDodcdProfile analyze(
        const hitboarder::HitboarderSummary& hitboarderSummary,
        const memory::MemoryReport& memoryReport,
        const GDodcdOptions& options = {}
    );

private:
    static LengthTag classifyLength(double durationSec) noexcept;
    static double powerMean(const std::vector<double>& values, double p) noexcept;
    static void detectStyleTags(
        const hitboarder::HitboarderSummary& summary,
        const memory::MemoryReport& memoryReport,
        const GDodcdOptions& options,
        GDodcdProfile& profile
    );
};

} // namespace geodan::gdodcd
