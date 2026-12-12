#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace geodan::hitboarder {

inline constexpr double kTickRate = 240.0;
inline constexpr double kDt = 1.0 / kTickRate;
inline constexpr double kUnitsPerBlock = 30.0;

enum class Gamemode : uint8_t {
    Cube = 0,
    Ship,
    Ball,
    UFO,
    Wave,
    Robot,
    Spider,
    OldSwing,
    NewSwing,
    Unknown
};

enum class SpeedTier : uint8_t {
    Slow0_5x = 0,
    Normal1x,
    Fast2x,
    Faster3x,
    Fastest4x
};

inline constexpr double speedUnitsPerSec(SpeedTier speed) noexcept {
    switch (speed) {
        case SpeedTier::Slow0_5x:  return 251.16;
        case SpeedTier::Normal1x:  return 311.58;
        case SpeedTier::Fast2x:    return 387.42;
        case SpeedTier::Faster3x:  return 468.00;
        case SpeedTier::Fastest4x: return 576.00;
    }
    return 311.58;
}

inline constexpr double speedMultiplier(SpeedTier speed) noexcept {
    switch (speed) {
        case SpeedTier::Slow0_5x:  return 0.806;
        case SpeedTier::Normal1x:  return 1.000;
        case SpeedTier::Fast2x:    return 1.243;
        case SpeedTier::Faster3x:  return 1.502;
        case SpeedTier::Fastest4x: return 1.849;
    }
    return 1.0;
}

enum class BorderKind : uint8_t {
    RedLethal = 0,
    BlueSolid,
    BlueHBlockSolid,
    BluePassablePlatform,
    BlueSlope
};

enum class PortalKind : uint8_t {
    None = 0,
    ModeCube,
    ModeShip,
    ModeBall,
    ModeUFO,
    ModeWave,
    ModeRobot,
    ModeSpider,
    ModeNewSwing,
    Speed0_5x,
    Speed1x,
    Speed2x,
    Speed3x,
    Speed4x,
    GravityNormal,
    GravityFlipped,
    SizeNormal,
    SizeMini,
    DualOn,
    DualOff,
    MirrorOn,
    MirrorOff,
    TeleportIn,
    TeleportOut,
    DirectionReverse,
    DirectionUp,
    DirectionDown,
    DirectionRight,
};

enum class InteractiveKind : uint8_t {
    None = 0,
    YellowOrb,
    PinkOrb,
    RedOrb,
    BlueOrb,
    GreenOrb,
    BlackOrb,
    SpiderOrb,
    DashOrb,
    YellowPad,
    PinkPad,
    RedPad,
    BluePad,
    SpiderPad,
    SecretOrUserCoin,
    HBlockModifier,
    JBlockModifier,
    DBlockModifier,
    SBlockModifier,
    MoveTrigger,
    ToggleTrigger,
    Trigger
};

struct AABB {
    double minX = 0.0;
    double minY = 0.0;
    double maxX = 0.0;
    double maxY = 0.0;

    [[nodiscard]] constexpr double centerX() const noexcept { return 0.5 * (minX + maxX); }
    [[nodiscard]] constexpr double centerY() const noexcept { return 0.5 * (minY + maxY); }
    [[nodiscard]] constexpr double width() const noexcept { return maxX - minX; }
    [[nodiscard]] constexpr double height() const noexcept { return maxY - minY; }

    [[nodiscard]] constexpr bool intersects(const AABB& other) const noexcept {
        return minX < other.maxX && maxX > other.minX &&
               minY < other.maxY && maxY > other.minY;
    }
};


enum class MinkowskiLayer : uint8_t {
    RedLethal = 0,       // Expanded spikes, saws, and inner/side/bottom lethal cores of solid blocks
    BlueLandingCap,      // Top landing surface (or bottom when gravity-inverted) of solids/slopes/platforms
    BlueCeilingCap,      // Ceiling surface for Ship/Ball/UFO/Spider/Wave or inverted-gravity landing
    GreenInteractive     // Expanded activation zone for portals, orbs, and pads
};

struct Vec2d {
    double x = 0.0;
    double y = 0.0;
};

struct MinkowskiHull {
    MinkowskiLayer layer = MinkowskiLayer::RedLethal;
    int32_t sourceObjectId = 0;
    uint32_t sourceObjectIndex = 0;
    AABB boundingBox{};
    std::vector<Vec2d> vertices; // Convex CCW polygon in GD world coordinates
};

[[nodiscard]] inline bool pointInConvexHull(const MinkowskiHull& hull, double px, double py) noexcept {
    if (px < hull.boundingBox.minX || px > hull.boundingBox.maxX ||
        py < hull.boundingBox.minY || py > hull.boundingBox.maxY) {
        return false;
    }
    const size_t n = hull.vertices.size();
    if (n < 3) return false;
    for (size_t i = 0; i < n; ++i) {
        const Vec2d& a = hull.vertices[i];
        const Vec2d& b = hull.vertices[(i + 1) % n];
        const double cross = (b.x - a.x) * (py - a.y) - (b.y - a.y) * (px - a.x);
        if (cross < -1e-7) return false;
    }
    return true;
}

[[nodiscard]] inline bool segmentIntersectsConvexHull(
    const MinkowskiHull& hull,
    double x0, double y0,
    double x1, double y1
) noexcept {
    const double segMinX = std::min(x0, x1);
    const double segMaxX = std::max(x0, x1);
    const double segMinY = std::min(y0, y1);
    const double segMaxY = std::max(y0, y1);
    if (segMaxX < hull.boundingBox.minX || segMinX > hull.boundingBox.maxX ||
        segMaxY < hull.boundingBox.minY || segMinY > hull.boundingBox.maxY) {
        return false;
    }
    if (pointInConvexHull(hull, x0, y0) || pointInConvexHull(hull, x1, y1)) {
        return true;
    }
    const size_t n = hull.vertices.size();
    if (n < 3) return false;
    const double dx = x1 - x0;
    const double dy = y1 - y0;
    double tEnter = 0.0;
    double tLeave = 1.0;
    for (size_t i = 0; i < n; ++i) {
        const Vec2d& a = hull.vertices[i];
        const Vec2d& b = hull.vertices[(i + 1) % n];
        const double nx = b.y - a.y;
        const double ny = -(b.x - a.x);
        const double num = nx * (a.x - x0) + ny * (a.y - y0);
        const double den = nx * dx + ny * dy;
        if (std::abs(den) < 1e-9) {
            if (num < 0.0) return false;
        } else {
            const double t = num / den;
            if (den < 0.0) {
                if (t > tEnter) tEnter = t;
            } else {
                if (t < tLeave) tLeave = t;
            }
            if (tEnter > tLeave) return false;
        }
    }
    return tEnter <= tLeave;
}

struct BorderBox {
    uint32_t objectIndex = 0;
    int32_t objectId = 0;
    BorderKind kind = BorderKind::BlueSolid;
    AABB bounds{};
    double rotationDeg = 0.0;
    int32_t groupId = 0;
    bool isInvisibleOrAlphaZero = false;
    bool isReachable = false;
    double minPlayerClearance = 1e9;
    std::vector<MinkowskiHull> normalHulls;
    std::vector<MinkowskiHull> miniHulls;
};

struct PortalObject {
    uint32_t objectIndex = 0;
    int32_t objectId = 0;
    PortalKind kind = PortalKind::None;
    AABB bounds{};
    int32_t linkId = 0;
    std::vector<MinkowskiHull> normalHulls;
    std::vector<MinkowskiHull> miniHulls;
};

struct InteractiveObject {
    uint32_t objectIndex = 0;
    int32_t objectId = 0;
    InteractiveKind kind = InteractiveKind::None;
    AABB bounds{};
    int32_t targetGroupId = 0;
    int32_t triggerDurationMs = 0;
    double triggerAlpha = 1.0;
    std::vector<MinkowskiHull> normalHulls;
    std::vector<MinkowskiHull> miniHulls;
    double moveDx = 0.0;
    double moveDy = 0.0;
    bool toggleActivate = true;
};

struct LevelMetadata {
    int64_t levelId = 0;
    uint64_t objectHash = 0;
    std::string levelName;
    bool isPlatformer = false;
    bool startsTwoPlayer = false;
    Gamemode startingGamemode = Gamemode::Cube;
    SpeedTier startingSpeed = SpeedTier::Normal1x;
    bool startsMini = false;
    bool startsFlippedGravity = false;
    bool startsDual = false;
    double songOffsetSec = 0.0;
    double maxObjectX = 0.0;
    double estimatedDurationSec = 0.0;
    uint32_t totalObjectCount = 0;
    uint32_t coinCount = 0;
    uint32_t triggerCount = 0;
};

struct PlayerState {
    uint32_t tick = 0;
    double timeSec = 0.0;
    double x = 0.0;
    double y = 0.0;
    double vy = 0.0;
    Gamemode gamemode = Gamemode::Cube;
    SpeedTier speed = SpeedTier::Normal1x;
    bool gravityFlipped = false;
    bool isMini = false;
    bool isDual = false;
    bool isMirrored = false;
    bool isGrounded = false;
    bool isHolding = false;
    bool clickedThisTick = false;

    // Secondary Dual icon kinematics (Stage 8)
    double dualY = 90.0;
    double dualVy = 0.0;
    bool dualGravityFlipped = true;
    bool dualIsGrounded = false;
    int8_t verticalTravelDir = 0;

    [[nodiscard]] AABB outerHitbox() const noexcept {
        if (gamemode == Gamemode::Wave) {
            const double half = isMini ? 3.0 : 5.0;
            return AABB{x - half, y - half, x + half, y + half};
        }
        const double half = isMini ? 9.0 : 15.0;
        return AABB{x - half, y - half, x + half, y + half};
    }

    [[nodiscard]] AABB innerSolidHitbox() const noexcept {
        if (gamemode == Gamemode::Wave) {
            const double half = isMini ? 1.8 : 3.0;
            return AABB{x - half, y - half, x + half, y + half};
        }
        const double half = isMini ? 2.7 : 4.5;
        return AABB{x - half, y - half, x + half, y + half};
    }

    [[nodiscard]] AABB dualOuterHitbox() const noexcept {
        const double half = isMini ? 9.0 : 15.0;
        return AABB{x - half, dualY - half, x + half, dualY + half};
    }

    [[nodiscard]] AABB dualInnerHitbox() const noexcept {
        const double half = isMini ? 2.7 : 4.5;
        return AABB{x - half, dualY - half, x + half, dualY + half};
    }
};

struct InputWindow {
    uint32_t startTick = 0;
    uint32_t endTick = 0;
    double timeSec = 0.0;
    double x = 0.0;
    Gamemode gamemode = Gamemode::Cube;
    bool isHoldAction = false;
    bool isOrbOrPad = false;
    uint32_t validTickSpan = 1;
    double windowDurationMs = 4.167;
    double rollingCps = 0.0;
    double nearestHazardDist = 1e9;
};

struct CandidatePath {
    uint32_t pathId = 0;
    bool reachesEnd = false;
    bool collectsCoin = false;
    bool isLikelySecretWay = false;
    bool usedTriggerBypass = false;
    double totalStrain = 0.0;
    double peakCps = 0.0;
    double averageCps = 0.0;
    std::vector<PlayerState> timeline;
    std::vector<InputWindow> inputWindows;
};

enum class AnalysisStatus : uint8_t {
    Ok = 0,
    UnsupportedPlatformer,
    EmptyLevel,
    ImpossibleOrNoPathFound,
    LowConfidenceHeavyTriggers
};

struct HitboarderSummary {
    AnalysisStatus status = AnalysisStatus::Ok;
    std::string statusMessage;
    LevelMetadata metadata{};
    std::vector<BorderBox> borders;
    std::vector<PortalObject> portals;
    std::vector<InteractiveObject> interactives;
    std::vector<CandidatePath> candidatePaths;
};


struct LiveSimulationSnapshot {
    uint32_t stageIndex = 1; // 1=Physics, 2=Memory, 3=GDodcd, 4=Dan
    std::string stageLabel = "Stage 1/4: Hitboarder 240 TPS";
    double currentX = 0.0;
    double targetEndX = 300.0;
    uint32_t currentTick = 0;
    uint32_t activeBranchCount = 0;
    uint32_t clickCount = 0;

    PlayerState leadPlayer{};
    std::vector<PlayerState> ghostBranches;
    std::vector<PlayerState> trail;
    std::vector<BorderBox> visibleBorders;
    std::vector<PortalObject> visiblePortals;
    std::vector<InteractiveObject> visibleInteractives;
    std::vector<MinkowskiHull> visibleHulls;
};

} // namespace geodan::hitboarder
