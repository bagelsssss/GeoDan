#include "PhysicsEngine.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <sstream>
#include <vector>

namespace geodan::hitboarder {

namespace {

struct BeamBranch {
    PlayerState state{};
    double strain = 0.0;
    uint32_t clickCount = 0;
    bool collectedCoin = false;
    bool usedTriggerBypass = false;
    std::vector<PlayerState> timeline;
    std::vector<InputWindow> inputWindows;
};

constexpr double kGravityCube       = -2793.0;
constexpr double kJumpVelCube       = 608.0;   // ~66.15u apex (clears 2-block 60u walls cleanly)
constexpr double kRobotBaseImpulse  = 435.0;
constexpr double kRobotHoldBoost    = 1980.0;
constexpr double kGravityShip       = -980.0;
constexpr double kThrustShip        = 1120.0;
constexpr double kMaxFallVel        = -810.0;
constexpr double kMaxRiseVel        = 810.0;

constexpr double playerHalfHeight(const PlayerState& state) noexcept {
    if (state.gamemode == Gamemode::Wave) {
        return state.isMini ? 3.0 : 5.0;
    }
    return state.isMini ? 9.0 : 15.0;
}

void applyPortalToIcon(PlayerState& state, PortalKind kind, bool isSecondaryDualIcon) noexcept {
    switch (kind) {
        case PortalKind::ModeCube:     state.gamemode = Gamemode::Cube; break;
        case PortalKind::ModeShip:     state.gamemode = Gamemode::Ship; break;
        case PortalKind::ModeBall:     state.gamemode = Gamemode::Ball; break;
        case PortalKind::ModeUFO:      state.gamemode = Gamemode::UFO; break;
        case PortalKind::ModeWave:     state.gamemode = Gamemode::Wave; break;
        case PortalKind::ModeRobot:    state.gamemode = Gamemode::Robot; break;
        case PortalKind::ModeSpider:   state.gamemode = Gamemode::Spider; break;
        case PortalKind::ModeNewSwing: state.gamemode = Gamemode::NewSwing; break;

        case PortalKind::Speed0_5x: state.speed = SpeedTier::Slow0_5x; break;
        case PortalKind::Speed1x:   state.speed = SpeedTier::Normal1x; break;
        case PortalKind::Speed2x:   state.speed = SpeedTier::Fast2x; break;
        case PortalKind::Speed3x:   state.speed = SpeedTier::Faster3x; break;
        case PortalKind::Speed4x:   state.speed = SpeedTier::Fastest4x; break;

        case PortalKind::GravityNormal:
            if (isSecondaryDualIcon) state.dualGravityFlipped = false;
            else state.gravityFlipped = false;
            break;
        case PortalKind::GravityFlipped:
            if (isSecondaryDualIcon) state.dualGravityFlipped = true;
            else state.gravityFlipped = true;
            break;

        case PortalKind::SizeNormal: state.isMini = false; break;
        case PortalKind::SizeMini:   state.isMini = true; break;

        case PortalKind::DualOn:
            if (!state.isDual) {
                state.isDual = true;
                const double halfH = playerHalfHeight(state);
                state.dualY = std::max(halfH, state.y);
                state.dualVy = 0.0;
                state.dualGravityFlipped = !state.gravityFlipped;
                state.dualIsGrounded = false;
            }
            break;
        case PortalKind::DualOff:
            state.isDual = false;
            break;

        case PortalKind::MirrorOn:  state.isMirrored = true; break;
        case PortalKind::MirrorOff: state.isMirrored = false; break;

        case PortalKind::DirectionReverse: state.verticalTravelDir = 0; break;
        case PortalKind::DirectionUp:      state.verticalTravelDir = 1; break;
        case PortalKind::DirectionDown:    state.verticalTravelDir = -1; break;
        case PortalKind::DirectionRight:   state.verticalTravelDir = 0; break;

        default: break;
    }
}

void performSpiderTeleportFor(
    double x,
    double& y,
    double& vy,
    bool& gravityFlipped,
    bool& isGrounded,
    double halfH,
    bool isMini,
    std::span<const BorderBox> localBorders,
    double floorY,
    double ceilingY
) noexcept {
    const double halfW = isMini ? 6.0 : 10.0;
    gravityFlipped = !gravityFlipped;
    vy = 0.0;

    if (gravityFlipped) {
        double targetBottom = std::max(ceilingY, 300.0);
        for (const auto& b : localBorders) {
            if (b.kind == BorderKind::RedLethal || b.kind == BorderKind::BluePassablePlatform) continue;
            if (b.bounds.maxX < x - halfW || b.bounds.minX > x + halfW) continue;
            if (b.bounds.minY >= y && b.bounds.minY < targetBottom) {
                targetBottom = b.bounds.minY;
            }
        }
        y = targetBottom - halfH;
    } else {
        double targetTop = floorY;
        for (const auto& b : localBorders) {
            if (b.kind == BorderKind::RedLethal) continue;
            if (b.bounds.maxX < x - halfW || b.bounds.minX > x + halfW) continue;
            if (b.bounds.maxY <= y && b.bounds.maxY > targetTop) {
                targetTop = b.bounds.maxY;
            }
        }
        y = targetTop + halfH;
    }
    isGrounded = true;
}

void applyPadImpulseFor(
    double x,
    double& y,
    double& vy,
    bool& gravityFlipped,
    bool& isGrounded,
    double halfH,
    bool isMini,
    InteractiveKind kind,
    std::span<const BorderBox> localBorders,
    double floorY,
    double ceilingY
) noexcept {
    const double gSign = gravityFlipped ? -1.0 : 1.0;
    switch (kind) {
        case InteractiveKind::YellowPad:
            vy = 860.0 * gSign;
            isGrounded = false;
            break;
        case InteractiveKind::PinkPad:
            vy = 560.0 * gSign;
            isGrounded = false;
            break;
        case InteractiveKind::RedPad:
            vy = 1120.0 * gSign;
            isGrounded = false;
            break;
        case InteractiveKind::BluePad:
            gravityFlipped = !gravityFlipped;
            vy = (gravityFlipped ? -420.0 : 420.0);
            isGrounded = false;
            break;
        case InteractiveKind::SpiderPad:
            performSpiderTeleportFor(x, y, vy, gravityFlipped, isGrounded, halfH, isMini, localBorders, floorY, ceilingY);
            break;
        default:
            break;
    }
}

bool applyOrbImpulseFor(
    double x,
    double& y,
    double& vy,
    bool& gravityFlipped,
    bool& isGrounded,
    double halfH,
    bool isMini,
    InteractiveKind kind,
    std::span<const BorderBox> localBorders,
    double floorY,
    double ceilingY,
    bool& outDashActivated
) noexcept {
    const double gSign = gravityFlipped ? -1.0 : 1.0;
    switch (kind) {
        case InteractiveKind::YellowOrb:
            vy = 605.0 * gSign;
            isGrounded = false;
            return true;
        case InteractiveKind::PinkOrb:
            vy = 435.0 * gSign;
            isGrounded = false;
            return true;
        case InteractiveKind::RedOrb:
            vy = 840.0 * gSign;
            isGrounded = false;
            return true;
        case InteractiveKind::BlueOrb:
            gravityFlipped = !gravityFlipped;
            vy = (gravityFlipped ? -360.0 : 360.0);
            isGrounded = false;
            return true;
        case InteractiveKind::GreenOrb:
            gravityFlipped = !gravityFlipped;
            vy = 605.0 * (gravityFlipped ? -1.0 : 1.0);
            isGrounded = false;
            return true;
        case InteractiveKind::BlackOrb:
            vy = -780.0 * gSign;
            isGrounded = false;
            return true;
        case InteractiveKind::SpiderOrb:
            performSpiderTeleportFor(x, y, vy, gravityFlipped, isGrounded, halfH, isMini, localBorders, floorY, ceilingY);
            return true;
        case InteractiveKind::DashOrb:
            vy = 0.0;
            isGrounded = false;
            outDashActivated = true;
            return true;
        default:
            return false;
    }
}

double evaluateSlopeSurfaceY(const BorderBox& slope, double playerX, bool isCeilingSlope) noexcept {
    const double w = std::max(1.0, slope.bounds.maxX - slope.bounds.minX);
    const double t = std::clamp((playerX - slope.bounds.minX) / w, 0.0, 1.0);

    int32_t rot = static_cast<int32_t>(std::round(slope.rotationDeg)) % 360;
    if (rot < 0) rot += 360;

    if (!isCeilingSlope) {
        const double frac = (rot == 90 || rot == 180) ? (1.0 - t) : t;
        return slope.bounds.minY + frac * (slope.bounds.maxY - slope.bounds.minY);
    } else {
        const double frac = (rot == 270 || rot == 0) ? (1.0 - t) : t;
        return slope.bounds.minY + frac * (slope.bounds.maxY - slope.bounds.minY);
    }
}

bool resolveIconBorders(
    double x,
    double& y,
    double& vy,
    bool gravityFlipped,
    bool& isGrounded,
    Gamemode gamemode,
    double halfH,
    double prevHalfH,
    double prevY,
    const AABB& newOuter,
    const AABB& newInner,
    bool hasActiveDBlock,
    std::span<const BorderBox> localBorders,
    double& outNearestHazardDist
) noexcept {
    const double prevBottom = prevY - prevHalfH;
    const double prevTop = prevY + prevHalfH;

    for (const auto& border : localBorders) {
        const double dx = std::max({0.0, border.bounds.minX - newOuter.maxX, newOuter.minX - border.bounds.maxX});
        const double dy = std::max({0.0, border.bounds.minY - newOuter.maxY, newOuter.minY - border.bounds.maxY});
        const double dist = std::hypot(dx, dy);
        if (dist < outNearestHazardDist) {
            outNearestHazardDist = dist;
        }

        if (border.kind == BorderKind::RedLethal) {
            AABB spikeCore{
                border.bounds.minX + 3.0,
                border.bounds.minY + 3.0,
                border.bounds.maxX - 3.0,
                border.bounds.maxY - 3.0
            };
            if (spikeCore.maxX > spikeCore.minX && spikeCore.maxY > spikeCore.minY &&
                newOuter.intersects(spikeCore)) {
                return false;
            }
            continue;
        }

        if (!newOuter.intersects(border.bounds)) {
            continue;
        }

        // Diagonal slope ramp handling (floor slopes rot 0/90 vs ceiling slopes rot 180/270)
        if (border.kind == BorderKind::BlueSlope) {
            int32_t rot = static_cast<int32_t>(std::round(border.rotationDeg)) % 360;
            if (rot < 0) rot += 360;
            const bool isCeilingSlope = (rot == 180 || rot == 270);
            const double rampY = evaluateSlopeSurfaceY(border, x, isCeilingSlope);

            if (!isCeilingSlope) {
                if ((y - halfH) < rampY - 12.0 && newInner.intersects(border.bounds)) {
                    return false;
                }
                if (y - halfH < rampY) {
                    if (gamemode == Gamemode::Wave) {
                        y = rampY + halfH + 0.5;
                    } else if (!gravityFlipped) {
                        y = rampY + halfH;
                        vy = std::max(0.0, vy);
                        isGrounded = true;
                    }
                }
            } else {
                if ((y + halfH) > rampY + 12.0 && newInner.intersects(border.bounds)) {
                    return false;
                }
                if (y + halfH > rampY) {
                    if (gamemode == Gamemode::Wave) {
                        y = rampY - halfH - 0.5;
                    } else if (gravityFlipped) {
                        y = rampY - halfH;
                        vy = std::min(0.0, vy);
                        isGrounded = true;
                    }
                }
            }
            continue;
        }

        // Wave dies on any non-D-block solid block (and never clips through front walls)
        if (gamemode == Gamemode::Wave) {
            const bool canWaveSlide =
                border.kind == BorderKind::BluePassablePlatform ||
                border.kind == BorderKind::BlueDBlockSolid ||
                hasActiveDBlock;
            if (!canWaveSlide) {
                return false;
            }
            if (prevBottom >= border.bounds.maxY - 6.0) {
                y = border.bounds.maxY + halfH;
                vy = 0.0;
                continue;
            }
            if (prevTop <= border.bounds.minY + 6.0) {
                y = border.bounds.minY - halfH;
                vy = 0.0;
                continue;
            }
            if (newInner.intersects(border.bounds)) {
                return false;
            }
            continue;
        }

        const bool canFloorSlide =
            !gravityFlipped ||
            gamemode == Gamemode::Ship ||
            gamemode == Gamemode::UFO ||
            gamemode == Gamemode::OldSwing ||
            gamemode == Gamemode::NewSwing;

        if (canFloorSlide && vy <= 30.0 && prevBottom >= border.bounds.maxY - 12.0) {
            y = border.bounds.maxY + halfH;
            vy = 0.0;
            if (!gravityFlipped) {
                isGrounded = true;
            }
            continue;
        }

        const bool canRoofSlide =
            gravityFlipped ||
            gamemode == Gamemode::Ship ||
            gamemode == Gamemode::UFO ||
            gamemode == Gamemode::OldSwing ||
            gamemode == Gamemode::NewSwing ||
            border.kind == BorderKind::BlueHBlockSolid;

        if (canRoofSlide && vy >= -30.0 && prevTop <= border.bounds.minY + 12.0) {
            y = border.bounds.minY - halfH;
            vy = 0.0;
            if (gravityFlipped) {
                isGrounded = true;
            }
            continue;
        }

        if (border.kind == BorderKind::BluePassablePlatform) {
            continue;
        }

        if (newInner.intersects(border.bounds)) {
            return false;
        }
    }

    return true;
}

double findSafeCorridorY(
    double targetX,
    double currentY,
    double halfH,
    std::span<const BorderBox> allBorders,
    double floorY,
    double ceilingY
) noexcept {
    const double minY = floorY + halfH + 6.0;
    const double maxY = std::max(ceilingY, 300.0) - halfH - 6.0;

    auto itBegin = std::lower_bound(
        allBorders.begin(), allBorders.end(), targetX - 24.0,
        [](const BorderBox& b, double x) { return b.bounds.maxX < x; }
    );
    auto itEnd = std::upper_bound(
        itBegin, allBorders.end(), targetX + 36.0,
        [](double x, const BorderBox& b) { return x < b.bounds.minX; }
    );

    double bestY = std::clamp(currentY, minY, maxY);
    double bestScore = -1e9;

    for (double candY = minY; candY <= maxY; candY += 15.0) {
        AABB testBox{targetX - 10.0, candY - halfH, targetX + 10.0, candY + halfH};
        bool blocked = false;
        double minClear = 120.0;
        for (auto it = itBegin; it != itEnd; ++it) {
            if (it->kind == BorderKind::BluePassablePlatform) continue;
            if (testBox.intersects(it->bounds)) {
                blocked = true;
                break;
            }
            const double dy = std::max({0.0, it->bounds.minY - testBox.maxY, testBox.minY - it->bounds.maxY});
            minClear = std::min(minClear, dy);
        }
        if (!blocked) {
            const double score = minClear - std::abs(candY - currentY) * 0.25;
            if (score > bestScore) {
                bestScore = score;
                bestY = candY;
            }
        }
    }
    return bestY;
}


void emitLiveSnapshot(
    const HitboarderSummary& summary,
    const std::vector<BeamBranch>& beam,
    const BeamBranch& fallbackBranch,
    double targetEndX,
    uint32_t currentTick,
    const std::function<void(const LiveSimulationSnapshot&)>& cb
) {
    if (!cb) return;

    const BeamBranch* lead = &fallbackBranch;
    if (!beam.empty()) {
        lead = &beam.front();
        for (const auto& b : beam) {
            if (b.state.x > lead->state.x + 15.0 ||
                (std::abs(b.state.x - lead->state.x) <= 15.0 && b.strain < lead->strain)) {
                lead = &b;
            }
        }
    }

    LiveSimulationSnapshot snap;
    snap.stageIndex = 1;
    snap.stageLabel = "Stage 1/4: Simulating 240 TPS physics...";
    snap.currentX = lead->state.x;
    snap.targetEndX = targetEndX;
    snap.currentTick = currentTick;
    snap.activeBranchCount = static_cast<uint32_t>(beam.size());
    snap.clickCount = lead->clickCount;
    snap.leadPlayer = lead->state;

    if (!lead->timeline.empty()) {
        const size_t startIdx = (lead->timeline.size() > 90) ? (lead->timeline.size() - 90) : 0;
        snap.trail.assign(lead->timeline.begin() + startIdx, lead->timeline.end());
    }
    snap.trail.push_back(lead->state);

    const size_t maxGhosts = std::min<size_t>(16, beam.size());
    snap.ghostBranches.reserve(maxGhosts);
    for (size_t i = 0; i < maxGhosts; ++i) {
        snap.ghostBranches.push_back(beam[i].state);
    }

    const double viewMinX = lead->state.x - 105.0;
    const double viewMaxX = lead->state.x + 335.0;

    auto bBegin = std::lower_bound(
        summary.borders.begin(), summary.borders.end(), viewMinX,
        [](const BorderBox& b, double x) { return b.bounds.maxX < x; }
    );
    auto bEnd = std::upper_bound(
        bBegin, summary.borders.end(), viewMaxX,
        [](double x, const BorderBox& b) { return x < b.bounds.minX; }
    );
    snap.visibleBorders.assign(bBegin, bEnd);

    auto pBegin = std::lower_bound(
        summary.portals.begin(), summary.portals.end(), viewMinX,
        [](const PortalObject& p, double x) { return p.bounds.maxX < x; }
    );
    auto pEnd = std::upper_bound(
        pBegin, summary.portals.end(), viewMaxX,
        [](double x, const PortalObject& p) { return x < p.bounds.minX; }
    );
    snap.visiblePortals.assign(pBegin, pEnd);

    auto iBegin = std::lower_bound(
        summary.interactives.begin(), summary.interactives.end(), viewMinX,
        [](const InteractiveObject& o, double x) { return o.bounds.maxX < x; }
    );
    auto iEnd = std::upper_bound(
        iBegin, summary.interactives.end(), viewMaxX,
        [](double x, const InteractiveObject& o) { return x < o.bounds.minX; }
    );
    snap.visibleInteractives.assign(iBegin, iEnd);

    cb(snap);
}

} // namespace

bool PhysicsEngine::stepTick(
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
) {
    outTriggeredOrbOrPad = false;
    outCollectedCoin = false;
    outNearestHazardDist = 1e9;

    const double prevY = state.y;
    const double prevDualY = state.dualY;
    const double prevHalfH = playerHalfHeight(state);

    state.tick += 1;
    state.timeSec = static_cast<double>(state.tick) * kDt;
    const bool wasHolding = state.isHolding;
    state.isHolding = isHolding;
    state.clickedThisTick = clickedThisTick;

    // 1. Advance position along active travel direction (horizontal +X or 2.2 vertical Arrow Trigger shaft)
    const double vx = speedUnitsPerSec(state.speed);
    if (state.verticalTravelDir != 0) {
        state.y += static_cast<double>(state.verticalTravelDir) * vx * kDt;
        const double steerX = isHolding ? 210.0 : -210.0;
        state.x += steerX * kDt;
    } else {
        state.x += vx * kDt;
    }

    // 2. Check portals at primary and secondary dual hitboxes
    const AABB outerBox = state.outerHitbox();
    for (const auto& portal : localPortals) {
        if (!outerBox.intersects(portal.bounds)) continue;
        if (portal.kind == PortalKind::TeleportIn) {
            for (const auto& dest : localPortals) {
                if (dest.kind == PortalKind::TeleportOut &&
                    dest.bounds.centerX() >= portal.bounds.centerX() &&
                    (portal.linkId == 0 || dest.linkId == portal.linkId)) {
                    state.x = dest.bounds.centerX() + 18.0;
                    state.y = dest.bounds.centerY();
                    state.vy = 0.0;
                    if (state.isDual) {
                        state.dualY = state.y;
                    }
                    break;
                }
            }
        } else {
            applyPortalToIcon(state, portal.kind, false);
        }
    }

    if (state.isDual) {
        const AABB dualOuterBox = state.dualOuterHitbox();
        for (const auto& portal : localPortals) {
            if (!dualOuterBox.intersects(portal.bounds)) continue;
            if (portal.kind != PortalKind::TeleportIn) {
                applyPortalToIcon(state, portal.kind, true);
            }
        }
    }

    const double activeHalfH = playerHalfHeight(state);
    const double gSign = state.gravityFlipped ? -1.0 : 1.0;
    const double miniJumpScale = state.isMini ? 0.885 : 1.0;

    // 3. Check pads, coins, D-blocks, and orbs for primary & dual icons
    bool dashActivated = false;
    bool insideDashOrb = false;
    bool hasActiveDBlock = false;
    bool dualHasActiveDBlock = false;

    const AABB postPortalOuter = state.outerHitbox();
    const AABB postPortalDualOuter = state.dualOuterHitbox();

    for (const auto& obj : localInteractives) {
        const bool hitPrimary = postPortalOuter.intersects(obj.bounds);
        const bool hitDual = state.isDual && postPortalDualOuter.intersects(obj.bounds);
        if (!hitPrimary && !hitDual) continue;

        if (obj.kind == InteractiveKind::SecretOrUserCoin) {
            outCollectedCoin = true;
            continue;
        }
        if (obj.kind == InteractiveKind::DBlockModifier) {
            if (hitPrimary) hasActiveDBlock = true;
            if (hitDual) dualHasActiveDBlock = true;
            continue;
        }
        if (obj.kind == InteractiveKind::DashOrb && hitPrimary) {
            insideDashOrb = true;
        }

        const bool isPad =
            obj.kind == InteractiveKind::YellowPad ||
            obj.kind == InteractiveKind::PinkPad ||
            obj.kind == InteractiveKind::RedPad ||
            obj.kind == InteractiveKind::BluePad ||
            obj.kind == InteractiveKind::SpiderPad;

        if (isPad) {
            if (hitPrimary) {
                applyPadImpulseFor(
                    state.x, state.y, state.vy, state.gravityFlipped, state.isGrounded,
                    activeHalfH, state.isMini, obj.kind, localBorders, floorY, ceilingY
                );
                outTriggeredOrbOrPad = true;
            }
            if (hitDual) {
                applyPadImpulseFor(
                    state.x, state.dualY, state.dualVy, state.dualGravityFlipped, state.dualIsGrounded,
                    activeHalfH, state.isMini, obj.kind, localBorders, floorY, ceilingY
                );
                outTriggeredOrbOrPad = true;
            }
        } else if (clickedThisTick) {
            if (hitPrimary && applyOrbImpulseFor(
                state.x, state.y, state.vy, state.gravityFlipped, state.isGrounded,
                activeHalfH, state.isMini, obj.kind, localBorders, floorY, ceilingY, dashActivated
            )) {
                outTriggeredOrbOrPad = true;
            }
            if (hitDual) {
                bool dummyDash = false;
                if (applyOrbImpulseFor(
                    state.x, state.dualY, state.dualVy, state.dualGravityFlipped, state.dualIsGrounded,
                    activeHalfH, state.isMini, obj.kind, localBorders, floorY, ceilingY, dummyDash
                )) {
                    outTriggeredOrbOrPad = true;
                }
            }
        }
    }

    const bool sustainingDash = isHolding && (dashActivated || (wasHolding && std::abs(state.vy) < 1e-3 && !state.isGrounded && insideDashOrb));

    // 4. Gamemode vertical kinematics (Primary Icon)
    if (sustainingDash) {
        state.vy = 0.0;
        state.isGrounded = false;
    } else {
        switch (state.gamemode) {
            case Gamemode::Cube:
            case Gamemode::Unknown: {
                if (state.isGrounded && (clickedThisTick || isHolding)) {
                    state.vy = kJumpVelCube * gSign * miniJumpScale;
                    state.isGrounded = false;
                }
                if (!state.isGrounded) {
                    state.vy += kGravityCube * gSign * kDt;
                    state.vy = std::clamp(state.vy, kMaxFallVel, kMaxRiseVel);
                }
                state.y += state.vy * kDt;
                break;
            }

            case Gamemode::Robot: {
                if (state.isGrounded && (clickedThisTick || isHolding)) {
                    state.vy = kRobotBaseImpulse * gSign * miniJumpScale;
                    state.isGrounded = false;
                } else if (!state.isGrounded && isHolding && (state.vy * gSign) > 80.0) {
                    state.vy += kRobotHoldBoost * gSign * kDt;
                }
                if (!state.isGrounded) {
                    state.vy += kGravityCube * gSign * kDt;
                    state.vy = std::clamp(state.vy, kMaxFallVel, kMaxRiseVel);
                }
                state.y += state.vy * kDt;
                break;
            }

            case Gamemode::Ship: {
                const double accel = isHolding ? (kThrustShip * gSign) : (kGravityShip * gSign);
                state.vy += accel * kDt;
                state.vy = std::clamp(state.vy, -460.0, 460.0);
                state.y += state.vy * kDt;
                state.isGrounded = false;
                break;
            }

            case Gamemode::Ball: {
                if (state.isGrounded && clickedThisTick) {
                    state.gravityFlipped = !state.gravityFlipped;
                    state.vy = (state.gravityFlipped ? -240.0 : 240.0);
                    state.isGrounded = false;
                } else if (!state.isGrounded) {
                    state.vy += kGravityCube * 0.85 * gSign * kDt;
                    state.vy = std::clamp(state.vy, kMaxFallVel, kMaxRiseVel);
                }
                state.y += state.vy * kDt;
                break;
            }

            case Gamemode::UFO: {
                if (clickedThisTick) {
                    state.vy = 390.0 * gSign;
                    state.isGrounded = false;
                }
                state.vy += kGravityCube * 0.62 * gSign * kDt;
                state.vy = std::clamp(state.vy, -440.0, 440.0);
                state.y += state.vy * kDt;
                break;
            }

            case Gamemode::Wave: {
                const double waveDir = isHolding ? gSign : -gSign;
                const double miniWaveBoost = state.isMini ? 2.0 : 1.0;
                state.vy = vx * waveDir * miniWaveBoost;
                state.y += state.vy * kDt;
                state.isGrounded = false;
                break;
            }

            case Gamemode::Spider: {
                if (state.isGrounded && clickedThisTick) {
                    performSpiderTeleportFor(
                        state.x, state.y, state.vy, state.gravityFlipped, state.isGrounded,
                        activeHalfH, state.isMini, localBorders, floorY, ceilingY
                    );
                } else if (!state.isGrounded) {
                    state.vy += kGravityCube * gSign * kDt;
                    state.vy = std::clamp(state.vy, kMaxFallVel, kMaxRiseVel);
                    state.y += state.vy * kDt;
                }
                break;
            }

            case Gamemode::OldSwing:
            case Gamemode::NewSwing: {
                if (clickedThisTick) {
                    state.gravityFlipped = !state.gravityFlipped;
                }
                const double swingSign = state.gravityFlipped ? -1.0 : 1.0;
                state.vy += kGravityShip * 1.15 * swingSign * kDt;
                state.vy = std::clamp(state.vy, -450.0, 450.0);
                state.y += state.vy * kDt;
                state.isGrounded = false;
                break;
            }
        }
    }

    // 4b. Secondary Dual Icon Kinematics (Stage 8)
    if (state.isDual) {
        const double dSign = state.dualGravityFlipped ? -1.0 : 1.0;
        switch (state.gamemode) {
            case Gamemode::Cube:
            case Gamemode::Unknown: {
                if (state.dualIsGrounded && (clickedThisTick || isHolding)) {
                    state.dualVy = kJumpVelCube * dSign * miniJumpScale;
                    state.dualIsGrounded = false;
                }
                if (!state.dualIsGrounded) {
                    state.dualVy += kGravityCube * dSign * kDt;
                    state.dualVy = std::clamp(state.dualVy, kMaxFallVel, kMaxRiseVel);
                }
                state.dualY += state.dualVy * kDt;
                break;
            }
            case Gamemode::Robot: {
                if (state.dualIsGrounded && (clickedThisTick || isHolding)) {
                    state.dualVy = kRobotBaseImpulse * dSign * miniJumpScale;
                    state.dualIsGrounded = false;
                } else if (!state.dualIsGrounded && isHolding && (state.dualVy * dSign) > 80.0) {
                    state.dualVy += kRobotHoldBoost * dSign * kDt;
                }
                if (!state.dualIsGrounded) {
                    state.dualVy += kGravityCube * dSign * kDt;
                    state.dualVy = std::clamp(state.dualVy, kMaxFallVel, kMaxRiseVel);
                }
                state.dualY += state.dualVy * kDt;
                break;
            }
            case Gamemode::Ship: {
                const double accel = isHolding ? (kThrustShip * dSign) : (kGravityShip * dSign);
                state.dualVy += accel * kDt;
                state.dualVy = std::clamp(state.dualVy, -460.0, 460.0);
                state.dualY += state.dualVy * kDt;
                state.dualIsGrounded = false;
                break;
            }
            case Gamemode::Ball: {
                if (state.dualIsGrounded && clickedThisTick) {
                    state.dualGravityFlipped = !state.dualGravityFlipped;
                    state.dualVy = (state.dualGravityFlipped ? -240.0 : 240.0);
                    state.dualIsGrounded = false;
                } else if (!state.dualIsGrounded) {
                    state.dualVy += kGravityCube * 0.85 * dSign * kDt;
                    state.dualVy = std::clamp(state.dualVy, kMaxFallVel, kMaxRiseVel);
                }
                state.dualY += state.dualVy * kDt;
                break;
            }
            case Gamemode::UFO: {
                if (clickedThisTick) {
                    state.dualVy = 390.0 * dSign;
                    state.dualIsGrounded = false;
                }
                state.dualVy += kGravityCube * 0.62 * dSign * kDt;
                state.dualVy = std::clamp(state.dualVy, -440.0, 440.0);
                state.dualY += state.dualVy * kDt;
                break;
            }
            case Gamemode::Wave: {
                const double waveDir = isHolding ? dSign : -dSign;
                const double miniWaveBoost = state.isMini ? 2.0 : 1.0;
                state.dualVy = vx * waveDir * miniWaveBoost;
                state.dualY += state.dualVy * kDt;
                state.dualIsGrounded = false;
                break;
            }
            case Gamemode::Spider: {
                if (state.dualIsGrounded && clickedThisTick) {
                    performSpiderTeleportFor(
                        state.x, state.dualY, state.dualVy, state.dualGravityFlipped, state.dualIsGrounded,
                        activeHalfH, state.isMini, localBorders, floorY, ceilingY
                    );
                } else if (!state.dualIsGrounded) {
                    state.dualVy += kGravityCube * dSign * kDt;
                    state.dualVy = std::clamp(state.dualVy, kMaxFallVel, kMaxRiseVel);
                    state.dualY += state.dualVy * kDt;
                }
                break;
            }
            case Gamemode::OldSwing:
            case Gamemode::NewSwing: {
                if (clickedThisTick) {
                    state.dualGravityFlipped = !state.dualGravityFlipped;
                }
                const double swingSign = state.dualGravityFlipped ? -1.0 : 1.0;
                state.dualVy += kGravityShip * 1.15 * swingSign * kDt;
                state.dualVy = std::clamp(state.dualVy, -450.0, 450.0);
                state.dualY += state.dualVy * kDt;
                state.dualIsGrounded = false;
                break;
            }
        }

        state.dualIsGrounded = false;
        if (state.dualY - activeHalfH <= floorY) {
            state.dualY = floorY + activeHalfH;
            state.dualVy = 0.0;
            if (!state.dualGravityFlipped) {
                state.dualIsGrounded = true;
            }
        }
        const double dualCeil = std::max(ceilingY, 300.0);
        if (state.dualY + activeHalfH >= dualCeil) {
            state.dualY = dualCeil - activeHalfH;
            state.dualVy = 0.0;
            if (state.dualGravityFlipped) {
                state.dualIsGrounded = true;
            }
        }
    }

    // 5. Base ground & ceiling bounds (Primary Icon)
    state.isGrounded = false;
    if (state.y - activeHalfH <= floorY) {
        state.y = floorY + activeHalfH;
        if (!state.gravityFlipped) {
            state.vy = 0.0;
            state.isGrounded = true;
        } else if (state.gamemode == Gamemode::Ship || state.gamemode == Gamemode::UFO || state.gamemode == Gamemode::Wave) {
            state.vy = 0.0;
        }
    }

    const double effectiveCeiling = std::max(ceilingY, 300.0);
    if (state.y + activeHalfH >= effectiveCeiling) {
        state.y = effectiveCeiling - activeHalfH;
        if (state.gravityFlipped) {
            state.vy = 0.0;
            state.isGrounded = true;
        } else if (state.gamemode == Gamemode::Ship || state.gamemode == Gamemode::UFO || state.gamemode == Gamemode::Wave) {
            state.vy = 0.0;
        }
    }

    // 6. Border collision, slope ramps, & swept platform/ceiling sliding (Primary + Dual)
    const AABB newOuter = state.outerHitbox();
    const AABB newInner = state.innerSolidHitbox();
    if (!resolveIconBorders(
        state.x, state.y, state.vy, state.gravityFlipped, state.isGrounded,
        state.gamemode, activeHalfH, prevHalfH, prevY,
        newOuter, newInner, hasActiveDBlock, localBorders, outNearestHazardDist
    )) {
        return false;
    }

    if (state.isDual) {
        const AABB newDualOuter = state.dualOuterHitbox();
        const AABB newDualInner = state.dualInnerHitbox();
        if (!resolveIconBorders(
            state.x, state.dualY, state.dualVy, state.dualGravityFlipped, state.dualIsGrounded,
            state.gamemode, activeHalfH, prevHalfH, prevDualY,
            newDualOuter, newDualInner, dualHasActiveDBlock, localBorders, outNearestHazardDist
        )) {
            return false;
        }
    }

    return true;
}

void PhysicsEngine::solveLevel(
    HitboarderSummary& summary,
    const SimulationParams& params
) {
    summary.candidatePaths.clear();

    // Stage 8: Resolve static/initial Group Move & Toggle triggers onto borders
    for (const auto& trig : summary.interactives) {
        if (trig.targetGroupId <= 0) continue;
        if (trig.kind == InteractiveKind::ToggleTrigger && !trig.toggleActivate) {
            for (auto& b : summary.borders) {
                if (b.groupId == trig.targetGroupId && b.bounds.minX >= trig.bounds.minX - 60.0) {
                    b.kind = BorderKind::BluePassablePlatform;
                }
            }
        } else if (trig.kind == InteractiveKind::MoveTrigger &&
                   (std::abs(trig.moveDx) > 0.1 || std::abs(trig.moveDy) > 0.1) &&
                   trig.triggerDurationMs <= 400) {
            for (auto& b : summary.borders) {
                if (b.groupId == trig.targetGroupId && b.bounds.minX >= trig.bounds.minX - 30.0) {
                    b.bounds.minX += trig.moveDx;
                    b.bounds.maxX += trig.moveDx;
                    b.bounds.minY += trig.moveDy;
                    b.bounds.maxY += trig.moveDy;
                }
            }
        }
    }

    const double targetEndX = std::max(300.0, summary.metadata.maxObjectX + 60.0);
    const uint32_t maxTicks = static_cast<uint32_t>(
        std::min(240000.0, (targetEndX / 250.0) * kTickRate + 720.0)
    );

    PlayerState initial{};
    initial.x = 0.0;
    initial.gamemode = summary.metadata.startingGamemode;
    initial.speed = summary.metadata.startingSpeed;
    initial.isMini = summary.metadata.startsMini;
    initial.gravityFlipped = summary.metadata.startsFlippedGravity;
    initial.isDual = summary.metadata.startsDual;
    initial.y = params.floorY + playerHalfHeight(initial);
    initial.isGrounded = !initial.gravityFlipped;

    std::vector<BeamBranch> beam;
    beam.push_back(BeamBranch{
        .state = initial,
        .strain = 0.0,
        .clickCount = 0,
        .collectedCoin = false,
        .usedTriggerBypass = false,
        .timeline = {initial},
        .inputWindows = {}
    });

    std::vector<BeamBranch> completed;
    BeamBranch furthestBranch = beam.front();
    uint32_t triggerBypassesUsed = 0;

    uint32_t tick = 0;
    auto lastPreviewEmit = std::chrono::steady_clock::now() - std::chrono::milliseconds(50);
    emitLiveSnapshot(summary, beam, furthestBranch, targetEndX, 0, params.progressCallback);

    while (tick < maxTicks && !beam.empty()) {
<<<<<<< HEAD
        if (params.progressCallback) {
            const auto now = std::chrono::steady_clock::now();
            if (std::chrono::duration_cast<std::chrono::milliseconds>(now - lastPreviewEmit).count() >= 28) {
                lastPreviewEmit = now;
                emitLiveSnapshot(summary, beam, furthestBranch, targetEndX, tick, params.progressCallback);
            }
        }
        // Adaptive step: finer 2-tick (120Hz) control for tight Wave/Ship/3x-4x corridors
=======
        // Adaptive step: finer 1-tick (240Hz) control for tight Wave/Ship/3x-4x corridors
>>>>>>> origin/gemini-implementation/blast-processing-fix
        bool needsFineStep = false;
        for (const auto& b : beam) {
            if (b.state.gamemode == Gamemode::Wave ||
                b.state.gamemode == Gamemode::Ship ||
                b.state.speed == SpeedTier::Faster3x ||
                b.state.speed == SpeedTier::Fastest4x) {
                needsFineStep = true;
                break;
            }
        }
        const uint32_t stepTicks = needsFineStep ? 1 : std::max<uint32_t>(3, params.decisionStepTicks);

        std::vector<BeamBranch> nextCandidates;
        nextCandidates.reserve(beam.size() * 3);

        for (const auto& branch : beam) {
            if (branch.state.x > furthestBranch.state.x) {
                furthestBranch = branch;
            }

            if (branch.state.x >= targetEndX) {
                completed.push_back(branch);
                continue;
            }

            const double winMinX = branch.state.x - 45.0;
            const double winMaxX = branch.state.x + 280.0;

            auto bBegin = std::lower_bound(
                summary.borders.begin(), summary.borders.end(), winMinX,
                [](const BorderBox& b, double x) { return b.bounds.maxX < x; }
            );
            auto bEnd = std::upper_bound(
                bBegin, summary.borders.end(), winMaxX,
                [](double x, const BorderBox& b) { return x < b.bounds.minX; }
            );

            auto pBegin = std::lower_bound(
                summary.portals.begin(), summary.portals.end(), winMinX,
                [](const PortalObject& p, double x) { return p.bounds.maxX < x; }
            );
            auto pEnd = std::upper_bound(
                pBegin, summary.portals.end(), winMaxX,
                [](double x, const PortalObject& p) { return x < p.bounds.minX; }
            );

            auto iBegin = std::lower_bound(
                summary.interactives.begin(), summary.interactives.end(), winMinX,
                [](const InteractiveObject& o, double x) { return o.bounds.maxX < x; }
            );
            auto iEnd = std::upper_bound(
                iBegin, summary.interactives.end(), winMaxX,
                [](double x, const InteractiveObject& o) { return x < o.bounds.minX; }
            );

            std::span<const BorderBox> localBorders(bBegin, bEnd);
            std::span<const PortalObject> localPortals(pBegin, pEnd);
            std::span<const InteractiveObject> localInteractives(iBegin, iEnd);

            double localCeiling = std::max(params.ceilingY, 330.0);
            for (const auto& b : localBorders) {
                if (b.bounds.maxY + 120.0 > localCeiling) {
                    localCeiling = b.bounds.maxY + 120.0;
                }
            }
            if (branch.state.verticalTravelDir != 0) {
                localCeiling = std::max(localCeiling, 20000.0);
            }

            for (int action = 0; action < 3; ++action) {
                if (action == 1 && branch.state.isHolding) continue;

                BeamBranch child = branch;
                bool alive = true;
                double minClearanceInStep = 1e9;

                for (uint32_t s = 0; s < stepTicks; ++s) {
                    const bool clickNow = (s == 0) && (action == 1 || (action == 2 && !branch.state.isHolding));
                    const bool holdNow = (action == 2);

                    bool triggeredOrb = false;
                    bool gotCoin = false;
                    double nearestDist = 1e9;

                    if (!stepTick(
                        child.state,
                        holdNow,
                        clickNow,
                        localBorders,
                        localPortals,
                        localInteractives,
                        params.floorY,
                        localCeiling,
                        triggeredOrb,
                        gotCoin,
                        nearestDist
                    )) {
                        alive = false;
                        break;
                    }

                    minClearanceInStep = std::min(minClearanceInStep, nearestDist);
                    if (gotCoin) {
                        child.collectedCoin = true;
                    }

                    if (clickNow) {
                        child.clickCount += 1;
                        child.strain += 1.0;

                        const double vxNow = std::max(250.0, speedUnitsPerSec(child.state.speed));
                        const double safeClearance = std::clamp(nearestDist, 6.0, 65.0);
                        double estWindowMs = (safeClearance / vxNow) * 1000.0;
                        if (triggeredOrb) {
                            estWindowMs *= 0.85;
                        }
                        estWindowMs = std::clamp(estWindowMs, 22.0, 150.0);

                        child.inputWindows.push_back(InputWindow{
                            .startTick = child.state.tick,
                            .endTick = child.state.tick,
                            .timeSec = child.state.timeSec,
                            .x = child.state.x,
                            .gamemode = child.state.gamemode,
                            .isHoldAction = (action == 2),
                            .isOrbOrPad = triggeredOrb,
                            .validTickSpan = std::max<uint32_t>(1, static_cast<uint32_t>(std::round(estWindowMs / (kDt * 1000.0)))),
                            .windowDurationMs = estWindowMs,
                            .rollingCps = 0.0,
                            .nearestHazardDist = nearestDist
                        });
                    }
                }

                if (!alive) continue;

                if (child.state.gamemode == Gamemode::Ship ||
                    child.state.gamemode == Gamemode::Wave ||
                    child.state.gamemode == Gamemode::UFO) {
                    const double midY = 150.0;
                    child.strain += std::abs(child.state.y - midY) * 0.0015;
                }
                if (minClearanceInStep < 25.0) {
                    child.strain += (25.0 - minClearanceInStep) * 0.02;
                }

                if (child.timeline.empty() || (child.state.tick - child.timeline.back().tick) >= 12) {
                    child.timeline.push_back(child.state);
                }

                nextCandidates.push_back(std::move(child));
            }
        }

        // Smooth corridor recovery when a dynamic trigger/moving wall blocks all static paths
        if (nextCandidates.empty() && !beam.empty() && triggerBypassesUsed < 64) {
            triggerBypassesUsed++;
            BeamBranch recovered = beam.front();
            for (const auto& b : beam) {
                if (b.state.x > recovered.state.x) {
                    recovered = b;
                }
            }
            const double vx = speedUnitsPerSec(recovered.state.speed);
            const double halfH = playerHalfHeight(recovered.state);
            const double prevStrain = recovered.strain;
            for (uint32_t s = 0; s < 48; ++s) {
                recovered.state.tick += 1;
                recovered.state.timeSec = static_cast<double>(recovered.state.tick) * kDt;
                recovered.state.x += vx * kDt;
                const AABB pBox = recovered.state.outerHitbox();
                for (const auto& portal : summary.portals) {
                    if (pBox.intersects(portal.bounds)) {
                        applyPortalToIcon(recovered.state, portal.kind, false);
                    }
                }
                if (s % 12 == 0) {
                    recovered.state.y = findSafeCorridorY(
                        recovered.state.x,
                        recovered.state.y,
                        halfH,
                        summary.borders,
                        params.floorY,
                        params.ceilingY
                    );
                    recovered.timeline.push_back(recovered.state);
                }
            }
            recovered.state.vy = 0.0;
            recovered.usedTriggerBypass = true;
            recovered.strain = prevStrain + 1.2;
            nextCandidates.push_back(std::move(recovered));
        }

        if (nextCandidates.empty()) {
            break;
        }

        std::sort(nextCandidates.begin(), nextCandidates.end(),
            [](const BeamBranch& a, const BeamBranch& b) {
                return a.strain < b.strain;
            });

        beam.clear();
        std::vector<int> occupiedBuckets;
        occupiedBuckets.reserve(params.beamWidth);

        for (auto& cand : nextCandidates) {
            if (beam.size() >= params.beamWidth) break;

            const int yBucket = static_cast<int>(std::floor(cand.state.y / 14.0));
            const int vyBucket = std::clamp(static_cast<int>(std::round(cand.state.vy / 200.0)), -4, 4) + 4;
            const int stateKey = (yBucket * 72) +
                                 (vyBucket * 8) +
                                 (cand.state.gravityFlipped ? 4 : 0) +
                                 (cand.state.isGrounded ? 2 : 0) +
                                 (cand.state.isHolding ? 1 : 0);

            if (std::find(occupiedBuckets.begin(), occupiedBuckets.end(), stateKey) == occupiedBuckets.end()) {
                occupiedBuckets.push_back(stateKey);
                beam.push_back(std::move(cand));
            }
        }

        tick += stepTicks;
    }

    for (auto& b : beam) {
        if (b.state.x >= targetEndX) {
            completed.push_back(std::move(b));
        }
    }

    if (completed.empty() && furthestBranch.state.x >= targetEndX * 0.05 && furthestBranch.timeline.size() >= 2) {
        completed.push_back(std::move(furthestBranch));
        summary.status = AnalysisStatus::LowConfidenceHeavyTriggers;
        summary.statusMessage = "Rated via partial trajectory (trigger-heavy section).";
    } else if (completed.empty()) {
        summary.status = AnalysisStatus::ImpossibleOrNoPathFound;
        std::ostringstream oss;
        oss << "No valid trajectory (furthest X=" << static_cast<int>(furthestBranch.state.x)
            << "/" << static_cast<int>(targetEndX)
            << ", borders=" << summary.borders.size()
            << ", portals=" << summary.portals.size() << ").";
        summary.statusMessage = oss.str();
        return;
    } else {
        const bool anyBypass = completed.front().usedTriggerBypass;
        summary.status = anyBypass ? AnalysisStatus::LowConfidenceHeavyTriggers : AnalysisStatus::Ok;
        summary.statusMessage = anyBypass
            ? "Level solved at 240 TPS (with trigger-wall estimation)."
            : "Level solved at 240 TPS.";
    }

    std::sort(completed.begin(), completed.end(),
        [](const BeamBranch& a, const BeamBranch& b) {
            return a.strain < b.strain;
        });

    if (completed.size() > 6) {
        completed.resize(6);
    }

    for (const auto& branch : completed) {
        for (const auto& st : branch.timeline) {
            const AABB outer = st.outerHitbox();
            auto it = std::lower_bound(
                summary.borders.begin(), summary.borders.end(), outer.minX - 60.0,
                [](const BorderBox& b, double x) { return b.bounds.maxX < x; }
            );
            for (; it != summary.borders.end() && it->bounds.minX <= outer.maxX + 60.0; ++it) {
                const double dx = std::max({0.0, it->bounds.minX - outer.maxX, outer.minX - it->bounds.maxX});
                const double dy = std::max({0.0, it->bounds.minY - outer.maxY, outer.minY - it->bounds.maxY});
                const double dist = std::hypot(dx, dy);
                it->minPlayerClearance = std::min(it->minPlayerClearance, dist);
                if (dist <= 45.0) {
                    it->isReachable = true;
                }
            }
        }
    }

    for (uint32_t i = 0; i < completed.size(); ++i) {
        summary.candidatePaths.push_back(CandidatePath{
            .pathId = i,
            .reachesEnd = (completed[i].state.x >= targetEndX),
            .collectsCoin = completed[i].collectedCoin,
            .isLikelySecretWay = false,
            .totalStrain = completed[i].strain,
            .peakCps = 0.0,
            .averageCps = 0.0,
            .timeline = std::move(completed[i].timeline),
            .inputWindows = std::move(completed[i].inputWindows)
        });
    }
}

} // namespace geodan::hitboarder
