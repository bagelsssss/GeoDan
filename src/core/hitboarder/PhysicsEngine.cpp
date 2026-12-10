#include "PhysicsEngine.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>

namespace geodan::hitboarder {

namespace {

// Calibrated 240 TPS Geometry Dash kinematics constants (units/sec and units/sec^2)
constexpr double kCubeGravity       = -2790.0;
constexpr double kCubeJumpImpulse   = 605.0;
constexpr double kCubeMaxFallSpeed  = 810.0;

constexpr double kRobotGravity      = -2790.0;
constexpr double kRobotBaseImpulse  = 430.0;
constexpr double kRobotHoldBoost    = 1950.0; // Sustained upward acceleration while holding
constexpr double kRobotMaxHoldSec   = 0.24;

constexpr double kShipGravity       = -1120.0;
constexpr double kShipThrust        = 2420.0;
constexpr double kShipMaxVy         = 440.0;

constexpr double kUfoGravity        = -1850.0;
constexpr double kUfoJumpImpulse    = 430.0;
constexpr double kUfoMaxVy          = 520.0;

constexpr double kBallGravity       = -2650.0;
constexpr double kBallMaxVy         = 780.0;

constexpr double kNewSwingGravity   = -1480.0;
constexpr double kNewSwingMaxVy     = 520.0;

constexpr double kOldSwingGravity   = -1720.0;
constexpr double kOldSwingMaxVy     = 560.0;

struct BeamNode {
    PlayerState state;
    uint32_t parentIndex = UINT32_MAX;
    uint32_t lastClickTick = 0;
    double robotHoldTimer = 0.0;
    double cumulativeStrain = 0.0;
    bool collectedCoin = false;
    std::vector<PlayerState> history;
    std::vector<InputWindow> windows;
};

// Spatial bucket key to deduplicate nearly identical states in the beam
struct StateBucketKey {
    int32_t yBucket;
    int32_t vyBucket;
    uint8_t gamemode;
    bool gravityFlipped;
    bool isGrounded;

    bool operator==(const StateBucketKey& o) const noexcept {
        return yBucket == o.yBucket && vyBucket == o.vyBucket &&
               gamemode == o.gamemode && gravityFlipped == o.gravityFlipped &&
               isGrounded == o.isGrounded;
    }
};

struct StateBucketHash {
    size_t operator()(const StateBucketKey& k) const noexcept {
        size_t h = static_cast<size_t>(k.yBucket) * 73856093ULL;
        h ^= static_cast<size_t>(k.vyBucket) * 19349663ULL;
        h ^= (static_cast<size_t>(k.gamemode) << 2) |
             (static_cast<size_t>(k.gravityFlipped) << 1) |
             static_cast<size_t>(k.isGrounded);
        return h;
    }
};

bool isCeilingLethalMode(Gamemode mode) noexcept {
    return mode == Gamemode::Cube || mode == Gamemode::Robot || mode == Gamemode::Wave;
}

bool isOrbKind(InteractiveKind kind) noexcept {
    switch (kind) {
        case InteractiveKind::YellowOrb:
        case InteractiveKind::PinkOrb:
        case InteractiveKind::RedOrb:
        case InteractiveKind::BlueOrb:
        case InteractiveKind::GreenOrb:
        case InteractiveKind::BlackOrb:
        case InteractiveKind::SpiderOrb:
        case InteractiveKind::DashOrb:
            return true;
        default:
            return false;
    }
}

bool isPadKind(InteractiveKind kind) noexcept {
    switch (kind) {
        case InteractiveKind::YellowPad:
        case InteractiveKind::PinkPad:
        case InteractiveKind::RedPad:
        case InteractiveKind::BluePad:
        case InteractiveKind::SpiderPad:
            return true;
        default:
            return false;
    }
}

} // namespace

double PhysicsEngine::computeAABBDistance(const AABB& a, const AABB& b) noexcept {
    double dx = 0.0;
    if (a.maxX < b.minX) dx = b.minX - a.maxX;
    else if (b.maxX < a.minX) dx = a.minX - b.maxX;

    double dy = 0.0;
    if (a.maxY < b.minY) dy = b.minY - a.maxY;
    else if (b.maxY < a.minY) dy = a.minY - b.maxY;

    return std::hypot(dx, dy);
}

double PhysicsEngine::raycastVerticalSurface(
    double x,
    double currentY,
    bool searchUpward,
    double halfHeight,
    std::span<const BorderBox> nearbyBorders,
    double floorY,
    double ceilingY,
    bool& outHitLethal
) noexcept {
    outHitLethal = false;
    double bestY = searchUpward ? (ceilingY - halfHeight) : (floorY + halfHeight);

    for (const auto& b : nearbyBorders) {
        if (x < b.bounds.minX || x > b.bounds.maxX) continue;

        if (searchUpward) {
            if (b.bounds.minY >= currentY && (b.bounds.minY - halfHeight) < bestY) {
                bestY = b.bounds.minY - halfHeight;
                outHitLethal = (b.kind == BorderKind::RedLethal);
            }
        } else {
            if (b.bounds.maxY <= currentY && (b.bounds.maxY + halfHeight) > bestY) {
                bestY = b.bounds.maxY + halfHeight;
                outHitLethal = (b.kind == BorderKind::RedLethal);
            }
        }
    }
    return bestY;
}

bool PhysicsEngine::stepTick(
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
) noexcept {
    outTriggeredOrbOrPad = false;
    outCollectedCoin = false;
    outClosestHazardDist = 1e9;

    const double prevY = state.y;
    state.tick++;
    state.timeSec = state.tick * kDt;
    state.isHolding = holdInput;
    state.clickedThisTick = clickPressedThisTick;

    // 1. Horizontal advance
    const double vx = speedUnitsPerSec(state.speed);
    state.x += vx * kDt;

    const double gravSign = state.gravityFlipped ? -1.0 : 1.0;
    const double miniScale = state.isMini ? 0.85 : 1.0;

    // 2. Check Orbs (on fresh click) and Pads (on contact)
    const AABB playerOuter = state.outerHitbox();
    bool actionConsumedByOrbOrPad = false;

    for (const auto& inter : nearbyInteractives) {
        if (!playerOuter.intersects(inter.bounds)) continue;

        if (inter.kind == InteractiveKind::SecretOrUserCoin) {
            outCollectedCoin = true;
            continue;
        }

        if (isPadKind(inter.kind)) {
            actionConsumedByOrbOrPad = true;
            outTriggeredOrbOrPad = true;
            state.isGrounded = false;
            switch (inter.kind) {
                case InteractiveKind::YellowPad:
                    state.vy = 760.0 * gravSign * miniScale;
                    break;
                case InteractiveKind::PinkPad:
                    state.vy = 520.0 * gravSign * miniScale;
                    break;
                case InteractiveKind::RedPad:
                    state.vy = 980.0 * gravSign * miniScale;
                    break;
                case InteractiveKind::BluePad:
                    state.gravityFlipped = !state.gravityFlipped;
                    state.vy = 320.0 * (state.gravityFlipped ? -1.0 : 1.0);
                    break;
                case InteractiveKind::SpiderPad: {
                    state.gravityFlipped = !state.gravityFlipped;
                    bool hitLethal = false;
                    const double halfH = state.isMini ? 9.0 : 15.0;
                    state.y = raycastVerticalSurface(
                        state.x, state.y, state.gravityFlipped, halfH,
                        nearbyBorders, floorY, ceilingY, hitLethal
                    );
                    if (hitLethal) return false;
                    state.vy = 0.0;
                    state.isGrounded = true;
                    break;
                }
                default:
                    break;
            }
        } else if (clickPressedThisTick && isOrbKind(inter.kind)) {
            actionConsumedByOrbOrPad = true;
            outTriggeredOrbOrPad = true;
            state.isGrounded = false;
            switch (inter.kind) {
                case InteractiveKind::YellowOrb:
                    state.vy = 615.0 * gravSign * miniScale;
                    break;
                case InteractiveKind::PinkOrb:
                    state.vy = 455.0 * gravSign * miniScale;
                    break;
                case InteractiveKind::RedOrb:
                    state.vy = 845.0 * gravSign * miniScale;
                    break;
                case InteractiveKind::BlueOrb:
                    state.gravityFlipped = !state.gravityFlipped;
                    state.vy = 290.0 * (state.gravityFlipped ? -1.0 : 1.0);
                    break;
                case InteractiveKind::GreenOrb:
                    state.gravityFlipped = !state.gravityFlipped;
                    state.vy = 615.0 * (state.gravityFlipped ? -1.0 : 1.0);
                    break;
                case InteractiveKind::BlackOrb:
                    state.vy = -780.0 * gravSign;
                    break;
                case InteractiveKind::SpiderOrb: {
                    state.gravityFlipped = !state.gravityFlipped;
                    bool hitLethal = false;
                    const double halfH = state.isMini ? 9.0 : 15.0;
                    state.y = raycastVerticalSurface(
                        state.x, state.y, state.gravityFlipped, halfH,
                        nearbyBorders, floorY, ceilingY, hitLethal
                    );
                    if (hitLethal) return false;
                    state.vy = 0.0;
                    state.isGrounded = true;
                    break;
                }
                case InteractiveKind::DashOrb:
                    state.vy = 0.0;
                    break;
                default:
                    break;
            }
        }
    }

    // 3. Gamemode-specific vertical integration
    if (!actionConsumedByOrbOrPad) {
        switch (state.gamemode) {
            case Gamemode::Cube:
            case Gamemode::Unknown: {
                if (state.isGrounded && holdInput) {
                    state.vy = kCubeJumpImpulse * gravSign * miniScale;
                    state.isGrounded = false;
                }
                if (!state.isGrounded) {
                    state.vy += (kCubeGravity * gravSign) * kDt;
                    state.vy = std::clamp(state.vy, -kCubeMaxFallSpeed, kCubeMaxFallSpeed);
                }
                state.y += state.vy * kDt;
                break;
            }
            case Gamemode::Robot: {
                if (state.isGrounded && clickPressedThisTick) {
                    state.vy = kRobotBaseImpulse * gravSign * miniScale;
                    state.isGrounded = false;
                } else if (!state.isGrounded && holdInput && (state.vy * gravSign) > 0.0) {
                    state.vy += (kRobotHoldBoost * gravSign) * kDt;
                }
                if (!state.isGrounded) {
                    state.vy += (kRobotGravity * gravSign) * kDt;
                    state.vy = std::clamp(state.vy, -kCubeMaxFallSpeed, kCubeMaxFallSpeed);
                }
                state.y += state.vy * kDt;
                break;
            }
            case Gamemode::Ship: {
                const double accel = holdInput ? kShipThrust : kShipGravity;
                state.vy += (accel * gravSign) * kDt;
                state.vy = std::clamp(state.vy, -kShipMaxVy, kShipMaxVy);
                state.y += state.vy * kDt;
                state.isGrounded = false;
                break;
            }
            case Gamemode::UFO: {
                if (clickPressedThisTick) {
                    state.vy = kUfoJumpImpulse * gravSign * miniScale;
                    state.isGrounded = false;
                }
                state.vy += (kUfoGravity * gravSign) * kDt;
                state.vy = std::clamp(state.vy, -kUfoMaxVy, kUfoMaxVy);
                state.y += state.vy * kDt;
                break;
            }
            case Gamemode::Ball: {
                if (state.isGrounded && clickPressedThisTick) {
                    state.gravityFlipped = !state.gravityFlipped;
                    state.isGrounded = false;
                    state.vy = 140.0 * (state.gravityFlipped ? -1.0 : 1.0);
                }
                const double newGravSign = state.gravityFlipped ? -1.0 : 1.0;
                if (!state.isGrounded) {
                    state.vy += (kBallGravity * newGravSign) * kDt;
                    state.vy = std::clamp(state.vy, -kBallMaxVy, kBallMaxVy);
                }
                state.y += state.vy * kDt;
                break;
            }
            case Gamemode::Wave: {
                const double slopeSign = holdInput ? 1.0 : -1.0;
                const double miniWaveBoost = state.isMini ? 2.0 : 1.0;
                state.vy = vx * slopeSign * gravSign * miniWaveBoost;
                state.y += state.vy * kDt;
                state.isGrounded = false;
                break;
            }
            case Gamemode::Spider: {
                if (state.isGrounded && clickPressedThisTick) {
                    state.gravityFlipped = !state.gravityFlipped;
                    bool hitLethal = false;
                    const double halfH = state.isMini ? 9.0 : 15.0;
                    state.y = raycastVerticalSurface(
                        state.x, state.y, state.gravityFlipped, halfH,
                        nearbyBorders, floorY, ceilingY, hitLethal
                    );
                    if (hitLethal) return false;
                    state.vy = 0.0;
                    state.isGrounded = true;
                } else if (!state.isGrounded) {
                    state.vy += (kBallGravity * gravSign) * kDt;
                    state.vy = std::clamp(state.vy, -kBallMaxVy, kBallMaxVy);
                    state.y += state.vy * kDt;
                }
                break;
            }
            case Gamemode::NewSwing: {
                if (clickPressedThisTick) {
                    state.gravityFlipped = !state.gravityFlipped;
                }
                const double swingGrav = state.gravityFlipped ? -1.0 : 1.0;
                state.vy += (kNewSwingGravity * swingGrav) * kDt;
                state.vy = std::clamp(state.vy, -kNewSwingMaxVy, kNewSwingMaxVy);
                state.y += state.vy * kDt;
                state.isGrounded = false;
                break;
            }
            case Gamemode::OldSwing: {
                if (clickPressedThisTick) {
                    state.gravityFlipped = !state.gravityFlipped;
                }
                const double oldGrav = state.gravityFlipped ? -1.0 : 1.0;
                state.vy += (kOldSwingGravity * oldGrav) * kDt;
                state.vy = std::clamp(state.vy, -kOldSwingMaxVy, kOldSwingMaxVy);
                state.y += state.vy * kDt;
                state.isGrounded = false;
                break;
            }
        }
    }

    // 4. Portal transitions
    const AABB updatedOuter = state.outerHitbox();
    for (const auto& portal : nearbyPortals) {
        if (!updatedOuter.intersects(portal.bounds)) continue;
        switch (portal.kind) {
            case PortalKind::ModeCube:       state.gamemode = Gamemode::Cube; break;
            case PortalKind::ModeShip:       state.gamemode = Gamemode::Ship; break;
            case PortalKind::ModeBall:       state.gamemode = Gamemode::Ball; break;
            case PortalKind::ModeUFO:        state.gamemode = Gamemode::UFO; break;
            case PortalKind::ModeWave:       state.gamemode = Gamemode::Wave; break;
            case PortalKind::ModeRobot:      state.gamemode = Gamemode::Robot; break;
            case PortalKind::ModeSpider:     state.gamemode = Gamemode::Spider; break;
            case PortalKind::ModeNewSwing:   state.gamemode = Gamemode::NewSwing; break;
            case PortalKind::Speed0_5x:      state.speed = SpeedTier::Slow0_5x; break;
            case PortalKind::Speed1x:        state.speed = SpeedTier::Normal1x; break;
            case PortalKind::Speed2x:        state.speed = SpeedTier::Fast2x; break;
            case PortalKind::Speed3x:        state.speed = SpeedTier::Faster3x; break;
            case PortalKind::Speed4x:        state.speed = SpeedTier::Fastest4x; break;
            case PortalKind::GravityNormal:  state.gravityFlipped = false; break;
            case PortalKind::GravityFlipped: state.gravityFlipped = true; break;
            case PortalKind::SizeNormal:     state.isMini = false; break;
            case PortalKind::SizeMini:       state.isMini = true; break;
            case PortalKind::DualOn:         state.isDual = true; break;
            case PortalKind::DualOff:        state.isDual = false; break;
            case PortalKind::MirrorOn:       state.isMirrored = true; break;
            case PortalKind::MirrorOff:      state.isMirrored = false; break;
            default: break;
        }
    }

    // 5. World Floor & Ceiling bounds
    const double halfH = state.isMini ? 9.0 : 15.0;
    if (state.y - halfH <= floorY) {
        if (state.gravityFlipped && isCeilingLethalMode(state.gamemode)) {
            return false; // Crashed into floor while upside-down in Cube/Robot/Wave
        }
        state.y = floorY + halfH;
        state.vy = 0.0;
        if (!state.gravityFlipped) state.isGrounded = true;
    } else if (state.y + halfH >= ceilingY) {
        if (!state.gravityFlipped && isCeilingLethalMode(state.gamemode)) {
            return false;
        }
        state.y = ceilingY - halfH;
        state.vy = 0.0;
        if (state.gravityFlipped) state.isGrounded = true;
    } else {
        state.isGrounded = false;
    }

    // 6. Red & Blue Border Collisions + Proximity Tracking
    const AABB outer = state.outerHitbox();
    const AABB inner = state.innerSolidHitbox();

    for (const auto& border : nearbyBorders) {
        if (border.kind == BorderKind::RedLethal) {
            const double dist = computeAABBDistance(outer, border.bounds);
            if (dist < outClosestHazardDist) {
                outClosestHazardDist = dist;
            }
            if (outer.intersects(border.bounds)) {
                return false;
            }
            continue;
        }

        // Blue Borders (Solids, Slabs, Slopes, H-Blocks)
        if (!outer.intersects(border.bounds)) continue;

        // Wave dies on touching any Blue solid (unless marked D-Block, future extension)
        if (state.gamemode == Gamemode::Wave) {
            return false;
        }

        // Check landing from above (normal gravity) or below (flipped gravity)
        const double prevBottom = prevY - halfH;
        const double prevTop = prevY + halfH;
        const double snapTolerance = 6.5;

        if (!state.gravityFlipped && state.vy <= 0.0 && prevBottom >= (border.bounds.maxY - snapTolerance)) {
            state.y = border.bounds.maxY + halfH;
            state.vy = 0.0;
            state.isGrounded = true;
            continue;
        }

        if (state.gravityFlipped && state.vy >= 0.0 && prevTop <= (border.bounds.minY + snapTolerance)) {
            state.y = border.bounds.minY - halfH;
            state.vy = 0.0;
            state.isGrounded = true;
            continue;
        }

        // One-way passable platforms don't crash from the sides/underside
        if (border.kind == BorderKind::BluePassablePlatform) {
            continue;
        }

        // Ceiling bump check for Ship/UFO/Ball/Spider/Swing or H-Block Cube/Robot
        if (!state.gravityFlipped && state.vy > 0.0 && prevTop <= (border.bounds.minY + snapTolerance)) {
            if (!isCeilingLethalMode(state.gamemode) || border.kind == BorderKind::BlueHBlockSolid) {
                state.y = border.bounds.minY - halfH;
                state.vy = 0.0;
                continue;
            }
        }
        if (state.gravityFlipped && state.vy < 0.0 && prevBottom >= (border.bounds.maxY - snapTolerance)) {
            if (!isCeilingLethalMode(state.gamemode) || border.kind == BorderKind::BlueHBlockSolid) {
                state.y = border.bounds.maxY + halfH;
                state.vy = 0.0;
                continue;
            }
        }

        // Front-face core collision -> fatal crash
        if (inner.intersects(border.bounds)) {
            return false;
        }
    }

    return true;
}

void PhysicsEngine::solveLevel(
    HitboarderSummary& summary,
    const SimulationParams& params
) {
    if (summary.status != AnalysisStatus::Ok) {
        return;
    }

    const double targetEndX = summary.metadata.maxObjectX + (6.0 * kUnitsPerBlock);
    const size_t maxTicks = static_cast<size_t>(
        std::ceil((summary.metadata.estimatedDurationSec + 5.0) * kTickRate)
    );

    PlayerState initialState;
    initialState.x = 0.0;
    initialState.y = params.floorY + (summary.metadata.startsMini ? 9.0 : 15.0);
    initialState.gamemode = summary.metadata.startingGamemode;
    initialState.speed = summary.metadata.startingSpeed;
    initialState.isMini = summary.metadata.startsMini;
    initialState.gravityFlipped = summary.metadata.startsFlippedGravity;
    initialState.isDual = summary.metadata.startsDual;
    initialState.isGrounded = true;

    std::vector<BeamNode> currentBeam;
    BeamNode root;
    root.state = initialState;
    root.history.push_back(initialState);
    currentBeam.push_back(std::move(root));

    std::vector<BeamNode> completedPaths;
    size_t totalExpandedStates = 0;
    size_t borderCursor = 0;
    size_t portalCursor = 0;
    size_t interCursor = 0;

    for (size_t tick = 0; tick < maxTicks && !currentBeam.empty(); ++tick) {
        // Determine spatial window of active beam
        double minX = currentBeam.front().state.x;
        double maxX = currentBeam.front().state.x;
        for (const auto& node : currentBeam) {
            minX = std::min(minX, node.state.x);
            maxX = std::max(maxX, node.state.x);
        }

        const double queryMinX = minX - 90.0;
        const double queryMaxX = maxX + 120.0;

        while (borderCursor < summary.borders.size() &&
               summary.borders[borderCursor].bounds.maxX < queryMinX) {
            borderCursor++;
        }
        size_t borderEnd = borderCursor;
        while (borderEnd < summary.borders.size() &&
               summary.borders[borderEnd].bounds.minX <= queryMaxX) {
            borderEnd++;
        }

        while (portalCursor < summary.portals.size() &&
               summary.portals[portalCursor].bounds.maxX < queryMinX) {
            portalCursor++;
        }
        size_t portalEnd = portalCursor;
        while (portalEnd < summary.portals.size() &&
               summary.portals[portalEnd].bounds.minX <= queryMaxX) {
            portalEnd++;
        }

        while (interCursor < summary.interactives.size() &&
               summary.interactives[interCursor].bounds.maxX < queryMinX) {
            interCursor++;
        }
        size_t interEnd = interCursor;
        while (interEnd < summary.interactives.size() &&
               summary.interactives[interEnd].bounds.minX <= queryMaxX) {
            interEnd++;
        }

        std::span<const BorderBox> activeBorders(
            summary.borders.data() + borderCursor, borderEnd - borderCursor
        );
        std::span<const PortalObject> activePortals(
            summary.portals.data() + portalCursor, portalEnd - portalCursor
        );
        std::span<const InteractiveObject> activeInteractives(
            summary.interactives.data() + interCursor, interEnd - interCursor
        );

        // Decide whether this tick allows input state branching
        const bool isDecisionTick = (tick % params.sampleIntervalTicks == 0);
        std::unordered_map<StateBucketKey, BeamNode, StateBucketHash> nextBuckets;

        for (const auto& parent : currentBeam) {
            if (parent.state.x >= targetEndX) {
                BeamNode finished = parent;
                completedPaths.push_back(std::move(finished));
                continue;
            }

            // Actions to evaluate: either continue current hold state, or branch (release vs click/hold)
            bool actions[2] = { parent.state.isHolding, !parent.state.isHolding };
            int actionCount = isDecisionTick ? 2 : 1;

            // Also force a decision tick if overlapping an orb or pad
            if (!isDecisionTick && !activeInteractives.empty()) {
                actionCount = 2;
            }

            for (int a = 0; a < actionCount; ++a) {
                const bool hold = actions[a];
                const bool freshClick = hold && !parent.state.isHolding;

                PlayerState nextState = parent.state;
                bool triggeredOrbOrPad = false;
                bool collectedCoin = false;
                double closestHazard = 1e9;

                bool alive = stepTick(
                    nextState,
                    hold,
                    freshClick,
                    activeBorders,
                    activePortals,
                    activeInteractives,
                    params.floorY,
                    params.ceilingY,
                    triggeredOrbOrPad,
                    collectedCoin,
                    closestHazard
                );

                totalExpandedStates++;
                if (!alive) continue;

                // Update border reachability & minimum clearance for surviving states
                const AABB outer = nextState.outerHitbox();
                for (size_t bi = borderCursor; bi < borderEnd; ++bi) {
                    const double d = computeAABBDistance(outer, summary.borders[bi].bounds);
                    if (d < 45.0) {
                        summary.borders[bi].isReachable = true;
                    }
                    if (d < summary.borders[bi].minPlayerClearance) {
                        summary.borders[bi].minPlayerClearance = d;
                    }
                }

                // Compute incremental mechanical strain for this tick
                double tickStrain = 0.0;
                if (closestHazard < 30.0) {
                    tickStrain += (30.0 - closestHazard) * 0.05;
                }
                if (freshClick || triggeredOrbOrPad) {
                    tickStrain += 0.35 * speedMultiplier(nextState.speed);
                }

                StateBucketKey key{
                    .yBucket = static_cast<int32_t>(std::floor(nextState.y / 8.0)),
                    .vyBucket = static_cast<int32_t>(std::floor(nextState.vy / 80.0)),
                    .gamemode = static_cast<uint8_t>(nextState.gamemode),
                    .gravityFlipped = nextState.gravityFlipped,
                    .isGrounded = nextState.isGrounded
                };

                const double candidateStrain = parent.cumulativeStrain + tickStrain;
                auto it = nextBuckets.find(key);
                if (it == nextBuckets.end() || candidateStrain < it->second.cumulativeStrain) {
                    BeamNode child;
                    child.state = nextState;
                    child.cumulativeStrain = candidateStrain;
                    child.collectedCoin = parent.collectedCoin || collectedCoin;
                    child.history = parent.history;
                    // Downsample stored timeline slightly (every 3 ticks = 80Hz) to keep memory compact
                    if (tick % 3 == 0) {
                        child.history.push_back(nextState);
                    }
                    child.windows = parent.windows;
                    if (freshClick || triggeredOrbOrPad) {
                        child.windows.push_back(InputWindow{
                            .startTick = nextState.tick,
                            .endTick = nextState.tick,
                            .timeSec = nextState.timeSec,
                            .x = nextState.x,
                            .gamemode = nextState.gamemode,
                            .isHoldAction = hold,
                            .isOrbOrPad = triggeredOrbOrPad,
                            .windowDurationMs = params.sampleIntervalTicks * kDt * 1000.0,
                            .nearestHazardDist = closestHazard
                        });
                    }
                    nextBuckets[key] = std::move(child);
                }
            }
        }

        if (totalExpandedStates > params.maxTotalStates) {
            summary.status = AnalysisStatus::LowConfidenceHeavyTriggers;
            summary.statusMessage = "Simulation depth cap reached; partial trajectory evaluated.";
            break;
        }

        // Prune beam down to top `beamWidth` nodes (preferring lowest strain & forward progress)
        std::vector<BeamNode> pruned;
        pruned.reserve(nextBuckets.size());
        for (auto& [k, node] : nextBuckets) {
            pruned.push_back(std::move(node));
        }

        std::sort(pruned.begin(), pruned.end(), [](const BeamNode& a, const BeamNode& b) {
            // Keep coin-collecting branches alive alongside lowest-strain main routes
            if (a.collectedCoin != b.collectedCoin) {
                return a.collectedCoin < b.collectedCoin;
            }
            return a.cumulativeStrain < b.cumulativeStrain;
        });

        if (pruned.size() > params.beamWidth) {
            pruned.resize(params.beamWidth);
        }
        currentBeam = std::move(pruned);
    }

    // Collect remaining active states if they progressed significantly
    for (auto& node : currentBeam) {
        if (node.state.x >= targetEndX * 0.90) {
            completedPaths.push_back(std::move(node));
        }
    }

    if (completedPaths.empty()) {
        summary.status = AnalysisStatus::ImpossibleOrNoPathFound;
        summary.statusMessage = "No valid trajectory reached the end of the level.";
        return;
    }

    // Sort completed paths by lowest cumulative strain (most natural intended route first)
    std::sort(completedPaths.begin(), completedPaths.end(), [](const BeamNode& a, const BeamNode& b) {
        return a.cumulativeStrain < b.cumulativeStrain;
    });

    // Export top 5 distinct candidate routes for Memory Analyzer & downstream engines
    const size_t maxExportPaths = std::min<size_t>(5, completedPaths.size());
    summary.candidatePaths.clear();
    for (size_t i = 0; i < maxExportPaths; ++i) {
        summary.candidatePaths.push_back(CandidatePath{
            .pathId = static_cast<uint32_t>(i),
            .reachesEnd = true,
            .collectsCoin = completedPaths[i].collectedCoin,
            .totalStrain = completedPaths[i].cumulativeStrain,
            .timeline = std::move(completedPaths[i].history),
            .inputWindows = std::move(completedPaths[i].windows)
        });
    }

    if (summary.status == AnalysisStatus::Ok) {
        summary.statusMessage = "Hitboarder 240 TPS simulation completed.";
    }
}

} // namespace geodan::hitboarder
