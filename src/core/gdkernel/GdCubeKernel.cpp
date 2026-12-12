#include "GdCubeKernel.hpp"

namespace geodan::gdkernel {

SpeedTierPhysics physicsForSpeed(hitboarder::SpeedTier speed) noexcept {
    const double vx = hitboarder::speedUnitsPerSec(speed);
    const double mul = hitboarder::speedMultiplier(speed);
    return SpeedTierPhysics{
        .speedUnitsPerSec = vx,
        .speedMultiplier = mul,
        .jumpImpulse = kCubeJumpVel1x,
        .gravityAccel = kCubeGravity1x
    };
}

} // namespace geodan::gdkernel
