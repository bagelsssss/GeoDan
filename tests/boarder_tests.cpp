// Unit checks for the clean-room boarder geometry. Run: geodan-boarder-tests
#include "core/boarder/BoarderGeometry.hpp"

#include <cmath>
#include <iostream>
#include <string>

using namespace geodan::boarder;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::cout << "FAIL line " << __LINE__ << ": " #c "\n"; ++fails; } } while (0)

static bool near(double a, double b) { return std::abs(a - b) < 1e-6; }

static void testGrowAndSweep() {
    AABB sq{0, 0, 10, 10};
    ConvexPoly g = growRect(sq, 2, 2);
    CHECK(pointInConvex(g, {11, 5}));
    CHECK(pointInConvex(g, {-2, -2}));      // corner on boundary counts as touching
    CHECK(!pointInConvex(g, {13, 5}));
    CHECK(!pointInConvex(g, {5, 12.5}));

    ConvexPoly tri = convexHull({{0, 0}, {10, 0}, {5, 8}});
    CHECK(tri.v.size() == 3);
    ConvexPoly tg = minkowskiWithBox(tri, 2, 2);
    CHECK(pointInConvex(tg, {5, 8}));
    CHECK(pointInConvex(tg, {-1.9, -1.9}));
    CHECK(!pointInConvex(tg, {-3, -3}));

    SweepHit h = sweepSegmentConvex({-5, 5}, {20, 5}, g);
    CHECK(h.hit && !h.startsInside);
    CHECK(near(h.t, 3.0 / 25.0));
    CHECK(near(h.normal.x, -1) && near(h.normal.y, 0));

    SweepHit v = sweepSegmentConvex({5, -5}, {5, 20}, g);
    CHECK(v.hit && near(v.t, 3.0 / 25.0));
    CHECK(near(v.normal.x, 0) && near(v.normal.y, -1));

    CHECK(!sweepSegmentConvex({-5, 20}, {20, 20}, g).hit);
    CHECK(!sweepSegmentConvex({-20, 5}, {-5, 5}, g).hit);

    SweepHit s = sweepSegmentConvex({5, 5}, {6, 5}, g);
    CHECK(s.hit && s.startsInside);

    // Fast motion cannot tunnel through a thin region.
    AABB thin{4.9, 0, 5.1, 10};
    CHECK(sweepSegmentConvex({0, 5}, {100, 5}, growRect(thin, 0, 0)).hit);

    // Corner grazing: slides past by a hair -> miss; slightly deeper -> hit.
    CHECK(!sweepSegmentConvex({-5, 0.5}, {0.5, -5}, g).hit);
    CHECK(sweepSegmentConvex({-5, 2}, {2, -5}, g).hit);
}

static void testSizesAndContacts() {
    PlayerSizes sz; // hazard 15, solid 9
    AABB block{-10, 0, 10, 10};   // top face at y=10, left face at x=-10
    ConvexPoly solid = solidRegion(block, sz);
    ConvexPoly hazard = hazardRegion(block, sz);

    // Landing: falls from above onto the top face (solid top at y = 10 + 9 = 19).
    CHECK(classifySolidSweep({0, 40}, {0, 5}, solid) == SolidContact::Landing);

    // Side crash: moves horizontally into the left face (x = -19).
    CHECK(classifySolidSweep({-40, 5}, {0, 5}, solid) == SolidContact::Crash);

    // Bottom crash: rises into the underside (y = -9) from below.
    CHECK(classifySolidSweep({0, -40}, {0, -5}, solid) == SolidContact::Crash);

    // Miss entirely.
    CHECK(classifySolidSweep({-40, 40}, {40, 40}, solid) == SolidContact::None);

    // Start already inside the solid region.
    CHECK(classifySolidSweep({0, 12}, {0, 5}, solid) == SolidContact::StartsInside);

    // Size split: x = -22 is outside the solid (-19) but inside the hazard (-25).
    CHECK(classifySolidSweep({-22, 40}, {-22, 5}, solid) == SolidContact::None);
    CHECK(sweepSegmentConvex({-22, 40}, {-22, 5}, hazard).hit);
}

int main() {
    testGrowAndSweep();
    testSizesAndContacts();
    std::cout << (fails == 0 ? "ALL PASS" : "FAILURES: " + std::to_string(fails)) << "\n";
    return fails != 0;
}
