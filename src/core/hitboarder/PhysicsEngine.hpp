#pragma once

#include "HitboarderTypes.hpp"
#include <functional>
#include <vector>
#include <span>

namespace geodan::hitboarder {

struct SimulationParams {
    double floorY = 0.0;
    double ceilingY = 300.0;
    uint32_t beamWidth = 256; // Fixed. Not user-configurable.
    uint32_t decisionStepTicks = 6; // 25ms action step at 240 TPS
    bool useRestartSearch = true;       // restart search (default) instead of the beam
    uint32_t maxRestartAttempts = 200000;
    size_t maxStateExpansions = 2000000;
    // Input passes: each pass searches for a route with at most this many inputs (presses).
    // The last route found is used. A pass that finds nothing keeps the previous route.
    std::vector<uint32_t> inputPasses = {120, 100, 70, 60};
    std::function<void(const LiveSimulationSnapshot&)> progressCallback = nullptr;
};

class PhysicsEngine {
public:
    static void solveLevel(
        HitboarderSummary& summary,
        const SimulationParams& params = {}
    );

    static bool stepTick(
        PlayerState& state,
        bool isHolding,
        bool clickedThisTick,
        std::span<const BorderBox> localBorders,
        std::span<const PortalObject> localPortals,
        std::span<const InteractiveObject> localInteractives,
        double floorY,
        double ceilingY,
        bool& outTriggeredOrbOrPad,
        bool& outCollectedCoin,
        double& outNearestHazardDist
    );
};

} // namespace geodan::hitboarder
