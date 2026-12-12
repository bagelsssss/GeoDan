#pragma once

// Boarder geometry (clean-room, no engine dependencies).
//
// Model: the player is a single point. Every hazard or solid is turned into a
// convex "forbidden region" by growing its shape by the player's half-size box
// (a Minkowski sum with a rectangle). The point touches the object exactly when
// it enters that grown region. Sweeping the point's path against the region
// finds the first contact, so fast motion cannot tunnel through thin hazards.

#include <vector>

namespace geodan::boarder {

struct Vec2 {
    double x = 0.0;
    double y = 0.0;
};

// Convex polygon with counter-clockwise vertices (y up).
struct ConvexPoly {
    std::vector<Vec2> v;
};

struct AABB {
    double minX = 0.0;
    double minY = 0.0;
    double maxX = 0.0;
    double maxY = 0.0;
};

// Result of sweeping a point's motion segment against a convex region.
struct SweepHit {
    bool hit = false;            // the segment touches the region
    bool startsInside = false;   // the segment starts inside (already touching)
    double t = 0.0;              // 0..1 along the segment, first contact
    Vec2 normal{};               // outward normal of the face that was entered
};

// Convex hull (monotone chain), counter-clockwise, collinear points removed.
ConvexPoly convexHull(std::vector<Vec2> points);

// Minkowski sum of a convex shape with the box [-halfW, halfW] x [-halfH, halfH].
ConvexPoly minkowskiWithBox(const ConvexPoly& shape, double halfW, double halfH);

// Axis-aligned rectangle grown by the player's half-size box.
ConvexPoly growRect(const AABB& rect, double halfW, double halfH);

// True when p lies inside or on the boundary of the convex polygon.
bool pointInConvex(const ConvexPoly& poly, Vec2 p);

// Sweep the point segment a -> b against a convex region.
SweepHit sweepSegmentConvex(Vec2 a, Vec2 b, const ConvexPoly& poly);

// Player collision sizes. Hazards use the full player box; solids use a smaller
// inner square, so grazing a block's corner can be safe while a hazard kills.
// Half-sizes are in level units. Values here are placeholders to be calibrated.
struct PlayerSizes {
    double hazardHalf = 15.0;
    double solidHalf = 9.0;
};

// Region a hazard kills the point in.
ConvexPoly hazardRegion(const AABB& rect, const PlayerSizes& sizes);

// Region a solid blocks the point in (inner square).
ConvexPoly solidRegion(const AABB& rect, const PlayerSizes& sizes);

enum class SolidContact {
    None,        // path never touches the solid
    Landing,     // comes down onto the top face while moving downward
    Crash,       // touches a side, the bottom, or a corner from any other direction
    StartsInside // the start point is already inside the solid's region
};

// Classify a point's motion a -> b against a solid's region.
SolidContact classifySolidSweep(Vec2 a, Vec2 b, const ConvexPoly& solidRegion);

} // namespace geodan::boarder
