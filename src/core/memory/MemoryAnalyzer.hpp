#pragma once

#include "MemoryTypes.hpp"

namespace geodan::memory {

class MemoryAnalyzer {
public:
    // Evaluates sightreadability, filters coin routes, counts non-coin divergent routes,
    // computes per-slice memory strain, and extracts the canonical mainIntendedPath.
    [[nodiscard]] static MemoryReport analyze(
        const hitboarder::HitboarderSummary& hitboarderSummary
    );

private:
    static void classifyCandidateRoutes(
        const hitboarder::HitboarderSummary& summary,
        MemoryReport& report
    );

    static void computeMemorySlices(
        const hitboarder::HitboarderSummary& summary,
        MemoryReport& report
    );
};

} // namespace geodan::memory
