#pragma once

#include "HitboarderTypes.hpp"
#include "LevelParser.hpp"
#include "PhysicsEngine.hpp"
#include <string_view>

namespace geodan::hitboarder {

class HitboarderAnalyzer {
public:
    [[nodiscard]] static HitboarderSummary analyze(
        std::string_view rawLevelData,
        int64_t levelId = 0,
        std::string_view levelName = "",
        const SimulationParams& params = {}
    );

private:
    static void refineInputWindowsAndCps(
        HitboarderSummary& summary,
        CandidatePath& path,
        const SimulationParams& params
    );
    static void detectAndRankSecretWays(HitboarderSummary& summary);
};

} // namespace geodan::hitboarder
