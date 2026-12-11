#pragma once

#include "GDodcdTypes.hpp"

namespace geodan::gdodcd {

class GDodcdAnalyzer {
public:
    [[nodiscard]] static GDodcdProfile analyze(
        const hitboarder::HitboarderSummary& hitboarderSummary,
        const memory::MemoryReport& memoryReport,
        const GDodcdOptions& options = {}
    );

private:
    static LengthTag classifyLength(double durationSec) noexcept;
    static double powerMean(const std::vector<double>& values, double p) noexcept;
    static double aggregateSkillsetGraph(const std::vector<double>& graph) noexcept;
    static void computeStyleSkillsets(
        const hitboarder::HitboarderSummary& summary,
        const memory::MemoryReport& memoryReport,
        const GDodcdOptions& options,
        GDodcdProfile& profile
    );
};

} // namespace geodan::gdodcd
