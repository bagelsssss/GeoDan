#include "PhysicsEngine.hpp"
#include "../gdkernel/GdCubeKernel.hpp"
#include "../pathfinder/RestartSearch.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <span>
#include <utility>
#include <cmath>
#include <sstream>
#include <queue>
#include <unordered_map>
#include <vector>

namespace geodan::hitboarder {

namespace {

// Objects are stored sorted by minX (see LevelParser). A binary search on maxX is wrong for
// that ordering, so query by minX and widen the lower bound by the widest object in the list.
template <typename T>
double maxWidthOf(std::span<T> v) {
    double w = 0.0;
    for (const auto& o : v) w = std::max(w, o.bounds.maxX - o.bounds.minX);
    return w;
}

template <typename T>
std::pair<T*, T*> rangeOverlappingX(std::span<T> v, double qMinX, double qMaxX, double maxWidth) {
    T* first = v.data();
    T* last = v.data() + v.size();
    T* b = std::lower_bound(first, last, qMinX - maxWidth,
        [](const T& o, double x) { return o.bounds.minX < x; });
    T* e = std::upper_bound(b, last, qMaxX,
        [](double x, const T& o) { return x < o.bounds.minX; });
    return {b, e};
}

struct BeamBranch {
    PlayerState state{};
    double strain = 0.0;
    uint32_t clickCount = 0;
    bool collectedCoin = false;
    bool usedTriggerBypass = false;
    std::vector<PlayerState> timeline;
    std::vector<InputWindow> inputWindows;
};

constexpr double kGravityCube = geodan::gdkernel::kCubeGravity1x;
constexpr double kJumpVelCube = geodan::gdkernel::kCubeJumpVel1x;
constexpr double kGravityShip = -980.0;
constexpr double kThrustShip  = 1120.0;
constexpr double kMaxFallVel  = geodan::gdkernel::kCubeMaxFallVel;
constexpr double kMaxRiseVel  = 810.0;

void applyPortal(PlayerState& state, PortalKind kind) noexcept {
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

        case PortalKind::GravityNormal:  state.gravityFlipped = false; break;
        case PortalKind::GravityFlipped: state.gravityFlipped = true; break;

        case PortalKind::SizeNormal: state.isMini = false; break;
        case PortalKind::SizeMini:   state.isMini = true; break;

        case PortalKind::DualOn:
            if (!state.isDual) {
                state.isDual = true;
                state.dualY = std::clamp(state.y + (state.gravityFlipped ? -60.0 : 60.0), 15.0, 285.0);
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

void performSpiderTeleport(
    PlayerState& state,
    std::span<const BorderBox> localBorders,
    double floorY,
    double ceilingY
) noexcept {
    const double halfH = (state.gamemode == Gamemode::Wave)
        ? (state.isMini ? 3.0 : 5.0)
        : (state.isMini ? 9.0 : 15.0);
    const double halfW = state.isMini ? 6.0 : 10.0;
    state.gravityFlipped = !state.gravityFlipped;
    state.vy = 0.0;

    if (state.gravityFlipped) {
        double targetBottom = std::max(ceilingY, 300.0);
        for (const auto& b : localBorders) {
            if (b.kind == BorderKind::RedLethal || b.kind == BorderKind::BluePassablePlatform) continue;
            if (b.bounds.maxX < state.x - halfW || b.bounds.minX > state.x + halfW) continue;
            if (b.bounds.minY >= state.y && b.bounds.minY < targetBottom) {
                targetBottom = b.bounds.minY;
            }
        }
        state.y = targetBottom - halfH;
    } else {
        double targetTop = floorY;
        for (const auto& b : localBorders) {
            if (b.kind == BorderKind::RedLethal) continue;
            if (b.bounds.maxX < state.x - halfW || b.bounds.minX > state.x + halfW) continue;
            if (b.bounds.maxY <= state.y && b.bounds.maxY > targetTop) {
                targetTop = b.bounds.maxY;
            }
        }
        state.y = targetTop + halfH;
    }
    state.isGrounded = true;
}

void applyPadImpulse(
    PlayerState& state,
    InteractiveKind kind,
    std::span<const BorderBox> localBorders,
    double floorY,
    double ceilingY
) noexcept {
    const double gSign = state.gravityFlipped ? -1.0 : 1.0;
    switch (kind) {
        case InteractiveKind::YellowPad:
            state.vy = 860.0 * gSign;
            state.isGrounded = false;
            break;
        case InteractiveKind::PinkPad:
            state.vy = 560.0 * gSign;
            state.isGrounded = false;
            break;
        case InteractiveKind::RedPad:
            state.vy = 1120.0 * gSign;
            state.isGrounded = false;
            break;
        case InteractiveKind::BluePad:
            state.gravityFlipped = !state.gravityFlipped;
            state.vy = (state.gravityFlipped ? -420.0 : 420.0);
            state.isGrounded = false;
            break;
        case InteractiveKind::SpiderPad:
            performSpiderTeleport(state, localBorders, floorY, ceilingY);
            break;
        default:
            break;
    }
}

bool applyOrbImpulse(
    PlayerState& state,
    InteractiveKind kind,
    std::span<const BorderBox> localBorders,
    double floorY,
    double ceilingY,
    bool& outDashActivated
) noexcept {
    const double gSign = state.gravityFlipped ? -1.0 : 1.0;
    switch (kind) {
        case InteractiveKind::YellowOrb:
            state.vy = 585.0 * gSign;
            state.isGrounded = false;
            return true;
        case InteractiveKind::PinkOrb:
            state.vy = 415.0 * gSign;
            state.isGrounded = false;
            return true;
        case InteractiveKind::RedOrb:
            state.vy = 820.0 * gSign;
            state.isGrounded = false;
            return true;
        case InteractiveKind::BlueOrb:
            state.gravityFlipped = !state.gravityFlipped;
            state.vy = (state.gravityFlipped ? -360.0 : 360.0);
            state.isGrounded = false;
            return true;
        case InteractiveKind::GreenOrb:
            state.gravityFlipped = !state.gravityFlipped;
            state.vy = 585.0 * (state.gravityFlipped ? -1.0 : 1.0);
            state.isGrounded = false;
            return true;
        case InteractiveKind::BlackOrb:
            state.vy = -780.0 * gSign;
            state.isGrounded = false;
            return true;
        case InteractiveKind::SpiderOrb:
            performSpiderTeleport(state, localBorders, floorY, ceilingY);
            return true;
        case InteractiveKind::DashOrb:
            state.vy = 0.0;
            state.isGrounded = false;
            outDashActivated = true;
            return true;
        default:
            return false;
    }
}

double evaluateSlopeSurfaceY(const BorderBox& slope, double playerX, bool flippedGravity) noexcept {
    const double w = std::max(1.0, slope.bounds.maxX - slope.bounds.minX);
    const double t = std::clamp((playerX - slope.bounds.minX) / w, 0.0, 1.0);

    int32_t rot = static_cast<int32_t>(std::round(slope.rotationDeg)) % 360;
    if (rot < 0) rot += 360;

    if (!flippedGravity) {
        const double frac = (rot == 90 || rot == 180) ? (1.0 - t) : t;
        return slope.bounds.minY + frac * (slope.bounds.maxY - slope.bounds.minY);
    } else {
        const double frac = (rot == 270 || rot == 0) ? (1.0 - t) : t;
        return slope.bounds.minY + frac * (slope.bounds.maxY - slope.bounds.minY);
    }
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

    const double maxW = maxWidthOf(allBorders);
    auto [itBegin, itEnd] = rangeOverlappingX(allBorders, targetX - 24.0, targetX + 36.0, maxW);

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

    const bool useMini = lead->state.isMini;
    auto appendVisibleHulls = [&](const auto& items) {
        for (const auto& item : items) {
            const auto& hulls = useMini ? item.miniHulls : item.normalHulls;
            for (const auto& h : hulls) {
                if (h.boundingBox.maxX >= viewMinX && h.boundingBox.minX <= viewMaxX) {
                    snap.visibleHulls.push_back(h);
                }
            }
        }
    };
    appendVisibleHulls(snap.visibleBorders);
    appendVisibleHulls(snap.visiblePortals);
    appendVisibleHulls(snap.visibleInteractives);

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
    const double prevX = state.x;
    outTriggeredOrbOrPad = false;
    outCollectedCoin = false;
    outNearestHazardDist = 1e9;

    const double prevY = state.y;
    const double halfH = state.isMini ? 9.0 : 15.0;
    const double gSign = state.gravityFlipped ? -1.0 : 1.0;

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

    // 2. Check portals at current hitbox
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
                        state.dualY = std::clamp(state.y + (state.dualGravityFlipped ? 60.0 : -60.0), 15.0, 285.0);
                    }
                    break;
                }
            }
        } else {
            applyPortal(state, portal.kind);
        }
    }

    // 3. Check pads, coins, and orbs
    bool dashActivated = false;
    bool insideDashOrb = false;
    for (const auto& obj : localInteractives) {
        if (!outerBox.intersects(obj.bounds)) continue;

        if (obj.kind == InteractiveKind::SecretOrUserCoin) {
            outCollectedCoin = true;
            continue;
        }
        if (obj.kind == InteractiveKind::DashOrb) {
            insideDashOrb = true;
        }

        if (obj.kind == InteractiveKind::YellowPad ||
            obj.kind == InteractiveKind::PinkPad ||
            obj.kind == InteractiveKind::RedPad ||
            obj.kind == InteractiveKind::BluePad ||
            obj.kind == InteractiveKind::SpiderPad) {
            applyPadImpulse(state, obj.kind, localBorders, floorY, ceilingY);
            outTriggeredOrbOrPad = true;
        } else if (clickedThisTick &&
                   applyOrbImpulse(state, obj.kind, localBorders, floorY, ceilingY, dashActivated)) {
            outTriggeredOrbOrPad = true;
        }
    }

    const bool sustainingDash = isHolding && (dashActivated || (wasHolding && std::abs(state.vy) < 1e-3 && !state.isGrounded && insideDashOrb));

    // 4. Gamemode vertical kinematics
    if (sustainingDash) {
        state.vy = 0.0;
        state.isGrounded = false;
    } else {
        switch (state.gamemode) {
            case Gamemode::Cube:
            case Gamemode::Robot: {
                if (state.isGrounded && (clickedThisTick || isHolding)) {
                    state.vy = kJumpVelCube * gSign;
                    state.isGrounded = false;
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
                const double waveVyMul = state.isMini ? 2.0 : 1.0;
                state.vy = vx * waveDir * waveVyMul;
                state.y += state.vy * kDt;
                state.isGrounded = false;
                break;
            }

            case Gamemode::Spider: {
                if (state.isGrounded && clickedThisTick) {
                    performSpiderTeleport(state, localBorders, floorY, ceilingY);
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

            default: {
                state.y += state.vy * kDt;
                break;
            }
        }
    }

    // 4b. Secondary Dual Icon Kinematics (Stage 8)
    if (state.isDual) {
        const double dSign = state.dualGravityFlipped ? -1.0 : 1.0;
        switch (state.gamemode) {
            case Gamemode::Cube:
            case Gamemode::Robot: {
                if (state.dualIsGrounded && (clickedThisTick || isHolding)) {
                    state.dualVy = kJumpVelCube * dSign;
                    state.dualIsGrounded = false;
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
                const double waveVyMul = state.isMini ? 2.0 : 1.0;
                state.dualVy = vx * waveDir * waveVyMul;
                state.dualY += state.dualVy * kDt;
                state.dualIsGrounded = false;
                break;
            }
            default: {
                state.dualY += state.dualVy * kDt;
                break;
            }
        }

        state.dualIsGrounded = false;
        if (state.dualY - halfH <= floorY) {
            state.dualY = floorY + halfH;
            if (!state.dualGravityFlipped) {
                state.dualVy = 0.0;
                state.dualIsGrounded = true;
            } else {
                state.dualVy = 0.0;
            }
        }
        const double dualCeil = std::max(ceilingY, 300.0);
        if (state.dualY + halfH >= dualCeil) {
            state.dualY = dualCeil - halfH;
            if (state.dualGravityFlipped) {
                state.dualVy = 0.0;
                state.dualIsGrounded = true;
            } else {
                state.dualVy = 0.0;
            }
        }
    }

    // 5. Base ground & ceiling bounds
    state.isGrounded = false;
    if (state.y - halfH <= floorY) {
        state.y = floorY + halfH;
        if (!state.gravityFlipped) {
            state.vy = 0.0;
            state.isGrounded = true;
        } else if (state.gamemode == Gamemode::Ship || state.gamemode == Gamemode::UFO || state.gamemode == Gamemode::Wave) {
            state.vy = 0.0;
        }
    }

    const double effectiveCeiling = std::max(ceilingY, 300.0);
    if (state.y + halfH >= effectiveCeiling) {
        state.y = effectiveCeiling - halfH;
        if (state.gravityFlipped) {
            state.vy = 0.0;
            state.isGrounded = true;
        } else if (state.gamemode == Gamemode::Ship || state.gamemode == Gamemode::UFO || state.gamemode == Gamemode::Wave) {
            state.vy = 0.0;
        }
    }

    // 6. Border collision, slope ramps, & swept platform/ceiling sliding
    const AABB newOuter = state.outerHitbox();
    const AABB newInner = state.innerSolidHitbox();
    const double prevBottom = prevY - halfH;
    const double prevTop = prevY + halfH;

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

        // Diagonal slope ramp handling (distinguish floor slopes rot 0/90 vs ceiling slopes rot 180/270)
        if (border.kind == BorderKind::BlueSlope) {
            int32_t rot = static_cast<int32_t>(std::round(border.rotationDeg)) % 360;
            if (rot < 0) rot += 360;
            const bool isCeilingSlope = (rot == 180 || rot == 270);
            const double rampY = evaluateSlopeSurfaceY(border, state.x, isCeilingSlope);

            if (!isCeilingSlope) {
                if (state.y - halfH < rampY) {
                    if (state.gamemode == Gamemode::Wave) {
                        // Wave slides along D-block/slope boundary instead of clipping through
                        state.y = rampY + halfH + 0.5;
                    } else if (!state.gravityFlipped) {
                        state.y = rampY + halfH;
                        state.vy = std::max(0.0, state.vy);
                        state.isGrounded = true;
                    }
                }
            } else {
                if (state.y + halfH > rampY) {
                    if (state.gamemode == Gamemode::Wave) {
                        state.y = rampY - halfH - 0.5;
                    } else if (state.gravityFlipped) {
                        state.y = rampY - halfH;
                        state.vy = std::min(0.0, state.vy);
                        state.isGrounded = true;
                    }
                }
            }
            continue;
        }

        // Wave: normal blocks are lethal on contact. Ground and ceiling are handled by the
        // floor/ceiling clamps above, and passable platforms are safe (wiki: Portals, safe contact).
        if (state.gamemode == Gamemode::Wave) {
            if (border.kind == BorderKind::BluePassablePlatform) continue;
            if (newInner.intersects(border.bounds)) return false;
            continue;
        }

        const bool canFloorSlide =
            !state.gravityFlipped ||
            state.gamemode == Gamemode::Ship ||
            state.gamemode == Gamemode::UFO ||
            state.gamemode == Gamemode::Wave ||
            state.gamemode == Gamemode::OldSwing ||
            state.gamemode == Gamemode::NewSwing;

        const bool waveFloorSlide = (state.gamemode == Gamemode::Wave && prevBottom >= border.bounds.maxY - 6.0);
        if ((canFloorSlide && state.vy <= 30.0 && prevBottom >= border.bounds.maxY - 12.0) || waveFloorSlide) {
            state.y = border.bounds.maxY + halfH;
            state.vy = 0.0;
            if (!state.gravityFlipped) {
                state.isGrounded = true;
            }
            continue;
        }

        const bool canRoofSlide =
            state.gravityFlipped ||
            state.gamemode == Gamemode::Ship ||
            state.gamemode == Gamemode::UFO ||
            state.gamemode == Gamemode::Wave ||
            state.gamemode == Gamemode::OldSwing ||
            state.gamemode == Gamemode::NewSwing ||
            border.kind == BorderKind::BlueHBlockSolid;

        const bool waveRoofSlide = (state.gamemode == Gamemode::Wave && prevTop <= border.bounds.minY + 6.0);
        if ((canRoofSlide && state.vy >= -30.0 && prevTop <= border.bounds.minY + 12.0) || waveRoofSlide) {
            state.y = border.bounds.minY - halfH;
            state.vy = 0.0;
            if (state.gravityFlipped) {
                state.isGrounded = true;
            }
            continue;
        }

        if (border.kind == BorderKind::BluePassablePlatform) {
            continue;
        }

        const auto& hulls = state.isMini ? border.miniHulls : border.normalHulls;
        bool checkedRedHull = false;
        for (const auto& hull : hulls) {
            if (hull.layer == MinkowskiLayer::RedLethal) {
                checkedRedHull = true;
                if (segmentIntersectsConvexHull(hull, prevX, prevY, state.x, state.y)) {
                    return false;
                }
            }
        }
        if (!checkedRedHull && newInner.intersects(border.bounds)) {
            return false;
        }
    }

    // Dual: the second icon's spike contact is lethal too. Icons cannot collide with each other.
    if (state.isDual) {
        const AABB dualOuter = state.dualOuterHitbox();
        for (const auto& border : localBorders) {
            if (border.kind != BorderKind::RedLethal) continue;
            AABB spikeCore{
                border.bounds.minX + 3.0,
                border.bounds.minY + 3.0,
                border.bounds.maxX - 3.0,
                border.bounds.maxY - 3.0
            };
            if (spikeCore.maxX > spikeCore.minX && spikeCore.maxY > spikeCore.minY &&
                dualOuter.intersects(spikeCore)) {
                return false;
            }
        }
    }

    return true;
}

namespace {

// Stage 8: resolve static/initial group move and toggle triggers onto borders.
void applyStaticTriggers(HitboarderSummary& summary) {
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
}

// Marks each border the given paths pass near (clearance and reachability).
void annotateReachability(
    HitboarderSummary& summary,
    const std::vector<BeamBranch>& paths,
    double maxBorderW
) {
    for (const auto& branch : paths) {
        for (const auto& st : branch.timeline) {
            const AABB outer = st.outerHitbox();
            auto [cBegin, cEnd] = rangeOverlappingX(std::span<BorderBox>(summary.borders), outer.minX - 60.0, outer.maxX + 60.0, maxBorderW);
            for (auto it = cBegin; it != cEnd; ++it) {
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
}

struct StateKey {
    int32_t xBucket = 0;
    int32_t yBucket = 0;
    int32_t vyBucket = 0;
    uint8_t mode = 0;
    uint8_t speed = 0;
    uint8_t flags = 0;

    bool operator==(const StateKey& o) const noexcept {
        return xBucket == o.xBucket &&
               yBucket == o.yBucket &&
               vyBucket == o.vyBucket &&
               mode == o.mode &&
               speed == o.speed &&
               flags == o.flags;
    }
};

struct StateKeyHash {
    size_t operator()(const StateKey& k) const noexcept {
        size_t h = static_cast<size_t>(static_cast<uint32_t>(k.xBucket)) * 2654435761ULL;
        h ^= static_cast<size_t>(static_cast<uint32_t>(k.yBucket)) * 2246822519ULL + (h << 6) + (h >> 2);
        h ^= static_cast<size_t>(static_cast<uint32_t>(k.vyBucket)) * 3266489917ULL + (h << 6) + (h >> 2);
        h ^= (static_cast<size_t>(k.mode) << 16) | (static_cast<size_t>(k.speed) << 8) | static_cast<size_t>(k.flags);
        return h;
    }
};

StateKey makeStateKey(const PlayerState& s) noexcept {
    const uint8_t dirBits = static_cast<uint8_t>(std::clamp<int>(s.verticalTravelDir + 1, 0, 2));
    const uint8_t flags = static_cast<uint8_t>(
        (s.gravityFlipped ? 1u : 0u) |
        (s.isMini ? 2u : 0u) |
        (s.isDual ? 4u : 0u) |
        (s.isGrounded ? 8u : 0u) |
        (s.isHolding ? 16u : 0u) |
        (dirBits << 5)
    );
    return StateKey{
        .xBucket = static_cast<int32_t>(std::floor(s.x / 15.0)),
        .yBucket = static_cast<int32_t>(std::floor(s.y / 6.0)),
        .vyBucket = static_cast<int32_t>(std::floor(s.vy / 60.0)),
        .mode = static_cast<uint8_t>(s.gamemode),
        .speed = static_cast<uint8_t>(s.speed),
        .flags = flags
    };
}

struct BucketEntry {
    uint32_t inputs = 0;
    double x = 0.0;
};

struct SearchNode {
    PlayerState state{};
    uint32_t inputs = 0;
    double strain = 0.0;
    uint32_t clickCount = 0;
    double minClearance = 1e9;
    bool collectedCoin = false;
    bool usedTriggerBypass = false;
    std::vector<PlayerState> timeline;
    std::vector<InputWindow> inputWindows;
};

double searchHeuristic(const SearchNode& n) noexcept {
    return n.state.x - static_cast<double>(n.inputs) * 32.0 - n.strain * 6.0;
}

struct SearchNodeLess {
    bool operator()(const SearchNode& a, const SearchNode& b) const noexcept {
        const double sa = searchHeuristic(a);
        const double sb = searchHeuristic(b);
        if (std::abs(sa - sb) > 1e-6) return sa < sb;
        if (std::abs(a.state.x - b.state.x) > 1e-6) return a.state.x < b.state.x;
        if (a.inputs != b.inputs) return a.inputs > b.inputs;
        if (std::abs(a.state.y - b.state.y) > 1e-6) return a.state.y < b.state.y;
        if (std::abs(a.state.vy - b.state.vy) > 1e-6) return a.state.vy < b.state.vy;
        if (a.state.isHolding != b.state.isHolding) return a.state.isHolding > b.state.isHolding;
        return a.state.gravityFlipped > b.state.gravityFlipped;
    }
};

void computeCpsMetrics(CandidatePath& path) noexcept {
    if (path.inputWindows.empty()) {
        path.peakCps = 0.0;
        path.averageCps = 0.0;
        return;
    }
    const double totalSec = path.timeline.empty()
        ? std::max(0.25, path.inputWindows.back().timeSec)
        : std::max(0.25, path.timeline.back().timeSec);
    path.averageCps = static_cast<double>(path.inputWindows.size()) / totalSec;

    double peak = 0.0;
    for (size_t i = 0; i < path.inputWindows.size(); ++i) {
        const double t0 = path.inputWindows[i].timeSec;
        size_t count = 0;
        for (size_t j = i; j < path.inputWindows.size() && path.inputWindows[j].timeSec <= t0 + 1.0; ++j) {
            ++count;
        }
        const double localCps = static_cast<double>(count);
        path.inputWindows[i].rollingCps = localCps;
        peak = std::max(peak, localCps);
    }
    path.peakCps = peak;
}

} // namespace

// Best-first state-space search over 240 TPS trajectories with input-budget passes,
// state-bucket dominance pruning, and a strict ceiling cap.
void solveWithRestartSearch(HitboarderSummary& summary, const SimulationParams& params) {
    summary.candidatePaths.clear();
    applyStaticTriggers(summary);

    const double maxBorderW = maxWidthOf(std::span<const BorderBox>(summary.borders));
    const double maxPortalW = maxWidthOf(std::span<const PortalObject>(summary.portals));
    const double maxInterW = maxWidthOf(std::span<const InteractiveObject>(summary.interactives));

    // Snap initial floor to top of solid block under spawn (x in 0..30), if present.
    SimulationParams local = params;
    double groundTop = -1e9;
    for (const auto& b : summary.borders) {
        if (b.kind != BorderKind::BlueSolid && b.kind != BorderKind::BlueHBlockSolid) continue;
        if (b.bounds.maxX > 0.0 && b.bounds.minX < 30.0 && b.bounds.maxY <= 60.0 && b.bounds.maxY > groundTop) {
            groundTop = b.bounds.maxY;
        }
    }
    if (groundTop > -1e8) {
        local.floorY = groundTop;
    }

    const double targetEndX = std::max(300.0, summary.metadata.maxObjectX + 60.0);
    const uint32_t maxTicks = static_cast<uint32_t>(
        std::min(240000.0, (targetEndX / 250.0) * kTickRate + 720.0)
    );

    PlayerState initial{};
    initial.x = 0.0;
    initial.y = local.floorY + (summary.metadata.startsMini ? 9.0 : 15.0);
    initial.gamemode = summary.metadata.startingGamemode;
    initial.speed = summary.metadata.startingSpeed;
    initial.isMini = summary.metadata.startsMini;
    initial.gravityFlipped = summary.metadata.startsFlippedGravity;
    initial.isDual = summary.metadata.startsDual;
    initial.isGrounded = !initial.gravityFlipped;
    initial.isHolding = false;

    const std::span<const BorderBox> allBorders(summary.borders);
    const std::span<const PortalObject> allPortals(summary.portals);
    const std::span<const InteractiveObject> allInteractives(summary.interactives);

    const size_t totalExpansionBudget = std::max<size_t>(200000, params.maxStateExpansions);
    std::vector<uint32_t> passes = params.inputPasses;
    if (passes.empty()) {
        passes = {120, 100, 70, 60};
    }

    bool haveBest = false;
    BeamBranch bestRoute{};
    uint32_t bestInputs = 0;
    double furthestX = 0.0;
    size_t totalExpansions = 0;
    std::ostringstream passLog;

    auto lastPreviewEmit = std::chrono::steady_clock::now() - std::chrono::milliseconds(50);
    std::vector<BeamBranch> previewStub;
    BeamBranch furthestStub{.state = initial, .timeline = {initial}};
    emitLiveSnapshot(summary, previewStub, furthestStub, targetEndX, 0, params.progressCallback);

    for (size_t passIdx = 0; passIdx < passes.size() && totalExpansions < totalExpansionBudget; ++passIdx) {
        const uint32_t maxInputs = passes[passIdx];
        const size_t remainingPasses = passes.size() - passIdx;
        const size_t passBudget = std::max<size_t>(
            10000,
            (totalExpansionBudget - totalExpansions) / remainingPasses
        );

        std::priority_queue<SearchNode, std::vector<SearchNode>, SearchNodeLess> open;
        std::unordered_map<StateKey, std::vector<BucketEntry>, StateKeyHash> visited;
        visited.reserve(65536);

        SearchNode root{};
        root.state = initial;
        root.timeline.push_back(initial);
        visited[makeStateKey(initial)].push_back(BucketEntry{0, initial.x});
        open.push(std::move(root));

        bool passFound = false;
        SearchNode passWinner{};
        size_t passExpansions = 0;

        while (!open.empty() && passExpansions < passBudget && totalExpansions < totalExpansionBudget) {
            SearchNode node = std::move(const_cast<SearchNode&>(open.top()));
            open.pop();
            ++passExpansions;
            ++totalExpansions;

            if (node.state.x > furthestX) {
                furthestX = node.state.x;
                furthestStub.state = node.state;
                furthestStub.strain = node.strain;
                furthestStub.clickCount = node.clickCount;
                furthestStub.timeline = node.timeline;
            }

            if (params.progressCallback && (passExpansions & 1023u) == 0u) {
                const auto now = std::chrono::steady_clock::now();
                if (std::chrono::duration_cast<std::chrono::milliseconds>(now - lastPreviewEmit).count() >= 28) {
                    lastPreviewEmit = now;
                    emitLiveSnapshot(summary, previewStub, furthestStub, targetEndX, node.state.tick, params.progressCallback);
                }
            }

            if (node.state.x >= targetEndX) {
                passFound = true;
                passWinner = std::move(node);
                break;
            }

            if (node.state.tick >= maxTicks) {
                continue;
            }

            const double winMinX = node.state.x - 45.0;
            const double winMaxX = node.state.x + 280.0;
            auto [bBegin, bEnd] = rangeOverlappingX(allBorders, winMinX, winMaxX, maxBorderW);
            auto [pBegin, pEnd] = rangeOverlappingX(allPortals, winMinX, winMaxX, maxPortalW);
            auto [iBegin, iEnd] = rangeOverlappingX(allInteractives, winMinX, winMaxX, maxInterW);
            const std::span<const BorderBox> localBorders(bBegin, bEnd);
            const std::span<const PortalObject> localPortals(pBegin, pEnd);
            const std::span<const InteractiveObject> localInteractives(iBegin, iEnd);

            // Strict ceiling cap: never raise localCeiling for normal horizontal geometry.
            double localCeiling = std::max(local.ceilingY, 330.0);
            if (node.state.verticalTravelDir != 0) {
                localCeiling = std::max(localCeiling, 20000.0);
            }

            const bool fineStep =
                node.state.gamemode == Gamemode::Wave ||
                node.state.gamemode == Gamemode::Ship ||
                node.state.speed == SpeedTier::Faster3x ||
                node.state.speed == SpeedTier::Fastest4x ||
                node.minClearance < 45.0;
            const uint32_t stepTicks = fineStep ? 1 : std::max<uint32_t>(3, params.decisionStepTicks);

            for (int holdChoice = 0; holdChoice <= 1; ++holdChoice) {
                const bool holdNow = (holdChoice == 1);
                const uint32_t inputDelta = (holdNow != node.state.isHolding) ? 1u : 0u;
                if (node.inputs + inputDelta > maxInputs) {
                    continue;
                }

                SearchNode next = node;
                next.inputs += inputDelta;

                bool alive = true;
                double minClearanceInStep = 1e9;

                for (uint32_t s = 0; s < stepTicks; ++s) {
                    const bool clickNow = (s == 0) && holdNow && !node.state.isHolding;
                    bool triggeredOrb = false;
                    bool gotCoin = false;
                    double nearestDist = 1e9;

                    if (!PhysicsEngine::stepTick(
                        next.state, holdNow, clickNow,
                        localBorders, localPortals, localInteractives,
                        local.floorY, localCeiling,
                        triggeredOrb, gotCoin, nearestDist)) {
                        alive = false;
                        break;
                    }

                    minClearanceInStep = std::min(minClearanceInStep, nearestDist);
                    if (gotCoin) {
                        next.collectedCoin = true;
                    }

                    if (clickNow) {
                        next.clickCount += 1;
                        next.strain += 1.0;

                        const double vxNow = std::max(250.0, speedUnitsPerSec(next.state.speed));
                        const double safeClearance = std::clamp(nearestDist, 6.0, 65.0);
                        double estWindowMs = (safeClearance / vxNow) * 1000.0;
                        if (triggeredOrb) {
                            estWindowMs *= 0.85;
                        }
                        estWindowMs = std::clamp(estWindowMs, 4.1667, 150.0);

                        next.inputWindows.push_back(InputWindow{
                            .startTick = next.state.tick,
                            .endTick = next.state.tick,
                            .timeSec = next.state.timeSec,
                            .x = next.state.x,
                            .gamemode = next.state.gamemode,
                            .isHoldAction = true,
                            .isOrbOrPad = triggeredOrb,
                            .validTickSpan = std::max<uint32_t>(1, static_cast<uint32_t>(std::round(estWindowMs / (kDt * 1000.0)))),
                            .windowDurationMs = estWindowMs,
                            .rollingCps = 0.0,
                            .nearestHazardDist = nearestDist
                        });
                    }

                    if (next.timeline.empty() || (next.state.tick - next.timeline.back().tick) >= 12) {
                        next.timeline.push_back(next.state);
                    }
                    if (next.state.x >= targetEndX) {
                        break;
                    }
                }

                if (!alive) {
                    continue;
                }

                next.minClearance = minClearanceInStep;
                if (next.state.gamemode == Gamemode::Ship ||
                    next.state.gamemode == Gamemode::Wave ||
                    next.state.gamemode == Gamemode::UFO) {
                    next.strain += std::abs(next.state.y - 150.0) * 0.0015;
                }
                if (minClearanceInStep < 25.0) {
                    next.strain += (25.0 - minClearanceInStep) * 0.02;
                }

                if (next.state.x < targetEndX) {
                    const StateKey key = makeStateKey(next.state);
                    auto& entries = visited[key];
                    bool dominated = false;
                    for (const auto& existing : entries) {
                        // Only prune when existing is at least as cheap AND at least as far in X.
                        if (existing.inputs <= next.inputs && existing.x >= next.state.x - 1e-6) {
                            dominated = true;
                            break;
                        }
                    }
                    if (dominated) {
                        continue;
                    }

                    constexpr size_t kMaxBucketEntries = 3;
                    if (entries.size() < kMaxBucketEntries) {
                        entries.push_back(BucketEntry{next.inputs, next.state.x});
                    } else {
                        auto worstIt = std::max_element(entries.begin(), entries.end(),
                            [](const BucketEntry& a, const BucketEntry& b) {
                                return (a.inputs != b.inputs) ? (a.inputs < b.inputs) : (a.x > b.x);
                            });
                        if (next.inputs < worstIt->inputs ||
                            (next.inputs == worstIt->inputs && next.state.x > worstIt->x)) {
                            *worstIt = BucketEntry{next.inputs, next.state.x};
                        }
                    }
                }

                open.push(std::move(next));
            }
        }

        if (passFound) {
            passLog << "[" << maxInputs << ": " << passWinner.inputs << " inputs] ";
            bestInputs = passWinner.inputs;
            bestRoute = BeamBranch{
                .state = passWinner.state,
                .strain = passWinner.strain,
                .clickCount = passWinner.clickCount,
                .collectedCoin = passWinner.collectedCoin,
                .usedTriggerBypass = passWinner.usedTriggerBypass,
                .timeline = std::move(passWinner.timeline),
                .inputWindows = std::move(passWinner.inputWindows)
            };
            haveBest = true;
        } else {
            passLog << "[" << maxInputs << ": none] ";
            if (haveBest) {
                break; // Keep tighter previous pass route
            }
        }
    }

    if (!haveBest) {
        summary.status = AnalysisStatus::ImpossibleOrNoPathFound;
        std::ostringstream oss;
        oss << "No route found by best-first search (expansions=" << totalExpansions
            << ", furthest X=" << static_cast<int>(furthestX)
            << "/" << static_cast<int>(targetEndX) << ").";
        summary.statusMessage = oss.str();
        return;
    }

    std::vector<BeamBranch> paths;
    paths.push_back(std::move(bestRoute));
    annotateReachability(summary, paths, maxBorderW);

    BeamBranch& route = paths.front();
    summary.status = AnalysisStatus::Ok;
    {
        std::ostringstream oss;
        oss << "Level solved by best-first search (inputs=" << bestInputs
            << ", passes " << passLog.str()
            << "expansions=" << totalExpansions << ").";
        summary.statusMessage = oss.str();
    }

    CandidatePath candidate{
        .pathId = 0,
        .reachesEnd = true,
        .collectsCoin = route.collectedCoin,
        .isLikelySecretWay = false,
        .usedTriggerBypass = false,
        .totalStrain = route.strain,
        .peakCps = 0.0,
        .averageCps = 0.0,
        .timeline = std::move(route.timeline),
        .inputWindows = std::move(route.inputWindows)
    };
    computeCpsMetrics(candidate);
    summary.candidatePaths.push_back(std::move(candidate));
}

void PhysicsEngine::solveLevel(
    HitboarderSummary& summary,
    const SimulationParams& params
) {
    if (params.useRestartSearch) {
        solveWithRestartSearch(summary, params);
        return;
    }

    summary.candidatePaths.clear();

    const double maxBorderW = maxWidthOf(std::span<BorderBox>(summary.borders));
    const double maxPortalW = maxWidthOf(std::span<PortalObject>(summary.portals));
    const double maxInterW = maxWidthOf(std::span<InteractiveObject>(summary.interactives));

    applyStaticTriggers(summary);

    const double targetEndX = std::max(300.0, summary.metadata.maxObjectX + 60.0);
    const uint32_t maxTicks = static_cast<uint32_t>(
        std::min(240000.0, (targetEndX / 250.0) * kTickRate + 720.0)
    );

    PlayerState initial{};
    initial.x = 0.0;
    initial.y = params.floorY + (summary.metadata.startsMini ? 9.0 : 15.0);
    initial.gamemode = summary.metadata.startingGamemode;
    initial.speed = summary.metadata.startingSpeed;
    initial.isMini = summary.metadata.startsMini;
    initial.gravityFlipped = summary.metadata.startsFlippedGravity;
    initial.isDual = summary.metadata.startsDual;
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
        if (params.progressCallback) {
            const auto now = std::chrono::steady_clock::now();
            if (std::chrono::duration_cast<std::chrono::milliseconds>(now - lastPreviewEmit).count() >= 28) {
                lastPreviewEmit = now;
                emitLiveSnapshot(summary, beam, furthestBranch, targetEndX, tick, params.progressCallback);
            }
        }
        // Adaptive step: finer 2-tick (120Hz) control for tight Wave/Ship/3x-4x corridors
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

            auto [bBegin, bEnd] = rangeOverlappingX(std::span<BorderBox>(summary.borders), winMinX, winMaxX, maxBorderW);
            auto [pBegin, pEnd] = rangeOverlappingX(std::span<PortalObject>(summary.portals), winMinX, winMaxX, maxPortalW);
            auto [iBegin, iEnd] = rangeOverlappingX(std::span<InteractiveObject>(summary.interactives), winMinX, winMaxX, maxInterW);

            std::span<const BorderBox> localBorders(bBegin, bEnd);
            std::span<const PortalObject> localPortals(pBegin, pEnd);
            std::span<const InteractiveObject> localInteractives(iBegin, iEnd);

            double localCeiling = std::max(params.ceilingY, 330.0);
            for (const auto& b : localBorders) {
                // Hazards must not raise the ceiling; only solid geometry does.
                if (b.kind == BorderKind::RedLethal) continue;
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
                        // Floor at 1 frame (240 Hz) so tight windows are representable; the
                        // timing score in GDodcdAnalyzer decides how much each width counts.
                        estWindowMs = std::clamp(estWindowMs, 4.1667, 150.0);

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
            const double halfH = recovered.state.isMini ? 9.0 : 15.0;
            const double prevStrain = recovered.strain;
            for (uint32_t s = 0; s < 48; ++s) {
                recovered.state.tick += 1;
                recovered.state.timeSec = static_cast<double>(recovered.state.tick) * kDt;
                recovered.state.x += vx * kDt;
                // Apply any portals crossed during the trigger-moved section
                const AABB pBox = recovered.state.outerHitbox();
                for (const auto& portal : summary.portals) {
                    if (pBox.intersects(portal.bounds)) {
                        applyPortal(recovered.state, portal.kind);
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
            // Inherit local pacing rather than injecting an artificial square-wave spike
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

        // Phase-quota selection: group candidates by vertical-velocity phase so that
        // low-strain grounded paths cannot crowd out early-jump (vy != 0) trajectories.
        // Pass 1 gives each non-empty phase an equal share of the beam (strain order
        // within a phase); pass 2 fills any remaining slots purely by strain.
        constexpr int kPhaseCount = 9;
        std::array<std::vector<size_t>, kPhaseCount> byPhase;
        for (size_t i = 0; i < nextCandidates.size(); ++i) {
            const int vyBucket = std::clamp(static_cast<int>(std::round(nextCandidates[i].state.vy / 200.0)), -4, 4) + 4;
            byPhase[static_cast<size_t>(vyBucket)].push_back(i);
        }
        size_t activePhases = 0;
        for (const auto& phase : byPhase) {
            if (!phase.empty()) ++activePhases;
        }
        const size_t quota = std::max<size_t>(1, params.beamWidth / std::max<size_t>(1, activePhases));

        beam.clear();
        std::vector<int> occupiedBuckets;
        occupiedBuckets.reserve(params.beamWidth);
        std::vector<bool> taken(nextCandidates.size(), false);

        auto tryAdd = [&](size_t idx) -> bool {
            auto& cand = nextCandidates[idx];
            const int yBucket = static_cast<int>(std::floor(cand.state.y / 14.0));
            const int vyBucket = std::clamp(static_cast<int>(std::round(cand.state.vy / 200.0)), -4, 4) + 4;
            const int stateKey = (yBucket * 72) +
                                 (vyBucket * 8) +
                                 (cand.state.gravityFlipped ? 4 : 0) +
                                 (cand.state.isGrounded ? 2 : 0) +
                                 (cand.state.isHolding ? 1 : 0);
            if (std::find(occupiedBuckets.begin(), occupiedBuckets.end(), stateKey) != occupiedBuckets.end()) {
                return false;
            }
            occupiedBuckets.push_back(stateKey);
            beam.push_back(std::move(cand));
            taken[idx] = true;
            return true;
        };

        for (const auto& phase : byPhase) {
            size_t added = 0;
            for (size_t idx : phase) {
                if (beam.size() >= params.beamWidth || added >= quota) break;
                if (tryAdd(idx)) ++added;
            }
        }
        for (size_t i = 0; i < nextCandidates.size() && beam.size() < params.beamWidth; ++i) {
            if (!taken[i]) tryAdd(i);
        }

        // Keep the beam ordered by strain so beam.front() remains the lead branch.
        std::sort(beam.begin(), beam.end(),
            [](const BeamBranch& a, const BeamBranch& b) {
                return a.strain < b.strain;
            });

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

    annotateReachability(summary, completed, maxBorderW);

    for (uint32_t i = 0; i < completed.size(); ++i) {
        summary.candidatePaths.push_back(CandidatePath{
            .pathId = i,
            .reachesEnd = (completed[i].state.x >= targetEndX),
            .collectsCoin = completed[i].collectedCoin,
            .isLikelySecretWay = false,
            .usedTriggerBypass = completed[i].usedTriggerBypass,
            .totalStrain = completed[i].strain,
            .peakCps = 0.0,
            .averageCps = 0.0,
            .timeline = std::move(completed[i].timeline),
            .inputWindows = std::move(completed[i].inputWindows)
        });
    }
}

} // namespace geodan::hitboarder
