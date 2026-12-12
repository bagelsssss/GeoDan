#pragma once

// Clean-room port of Geometry Dash 2.2081 Cube movement constants
// (MIT reference: StarryDawn72/open-source-gd-project)

#include "../hitboarder/HitboarderTypes.hpp"

namespace geodan::gdkernel {

struct SpeedTierPhysics {
    double speedUnitsPerSec;
    double speedMultiplier;
    double jumpImpulse;
    double gravityAccel;
};

inline constexpr double kTickRate240 = 240.0;
inline constexpr double kDt240 = 1.0 / kTickRate240;

// 1.0x speed baseline and 2.2081 PlayerObject vertical integration constants
inline constexpr double kBaseSpeed1x    = 311.58;
inline constexpr double kCubeJumpVel1x  = 11.180032 * 60.0 * 0.9;    // ~603.7217 u/s (~70.3 px apex)
inline constexpr double kCubeGravity1x  = -0.958199 * 3600.0 * 0.9;  // ~-3104.5648 u/s^2
inline constexpr double kCubeMaxFallVel = -15.0 * 60.0 * 0.9;        // -810.0 u/s
inline constexpr double kCubeMaxRiseVel = 15.0 * 60.0 * 0.9;         // +810.0 u/s

[[nodiscard]] SpeedTierPhysics physicsForSpeed(hitboarder::SpeedTier speed) noexcept;

} // namespace geodan::gdkernel
