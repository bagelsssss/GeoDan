#pragma once

#include "HitboarderTypes.hpp"
#include <span>

namespace geodan::hitboarder {

struct SimulationParams {
    size_t beamWidth = 48;              // Max active trajectory states kept per step
    size_t sampleIntervalTicks = 6;     // Branch decision cadence (6 ticks = 25ms at 240 TPS)
    double floorY = 0.0;                // Base ground plane Y
    double ceilingY = 900.0;            // Default open-sky ceiling Y
    size_t maxTotalStates = 250000;     // Safety cap for heavy 2.2 trigger/branching levels
};

class PhysicsEngine {
public:
    // Advances a single PlayerState by 1 tick (1/240s) given hold/click inputs
    // and resolves portals, pads, orbs, and Red/Blue border collisions.
    // Returns false if the player dies on this tick.
    [[nodiscard]] static bool stepTick(
        PlayerState& state,
        bool holdInput,
        bool clickPressedThisTick,
        std::span<const BorderBox> nearbyBorders,
        std::span<const PortalObject> nearbyPortals,
        std::span<const InteractiveObject> nearbyInteractives,
        double floorY,
        double ceilingY,
        bool& outTriggeredOrbOrPad,
        bool& outCollectedCoin,
        double& outClosestHazardDist
    ) noexcept;

    // Runs a bounded 240 TPS beam search across the entire parsed level,
    // populating candidatePaths and updating border reachability/clearance.
    static void solveLevel(
        HitboarderSummary& summary,
        const SimulationParams& params = {}
    );

private:
    static double computeAABBDistance(const AABB& a, const AABB& b) noexcept;
    static double raycastVerticalSurface(
        double x,
        double currentY,
        bool searchUpward,
        double halfHeight,
        std::span<const BorderBox> nearbyBorders,
        double floorY,
        double ceilingY,
        bool& outHitLethal
    ) noexcept;
};

} // namespace geodan::hitboarder
