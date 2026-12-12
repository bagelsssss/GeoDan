#include "BoarderGeometry.hpp"

#include <algorithm>
#include <cmath>

namespace geodan::boarder {

namespace {

constexpr double kEps = 1e-9;

double cross(Vec2 o, Vec2 a, Vec2 b) {
    return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
}

Vec2 sub(Vec2 a, Vec2 b) { return {a.x - b.x, a.y - b.y}; }
Vec2 add(Vec2 a, Vec2 b) { return {a.x + b.x, a.y + b.y}; }
double dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }

} // namespace

ConvexPoly convexHull(std::vector<Vec2> pts) {
    ConvexPoly out;
    if (pts.size() < 3) {
        out.v = std::move(pts);
        return out;
    }

    std::sort(pts.begin(), pts.end(), [](Vec2 a, Vec2 b) {
        return (a.x < b.x) || (a.x == b.x && a.y < b.y);
    });
    pts.erase(std::unique(pts.begin(), pts.end(), [](Vec2 a, Vec2 b) {
        return std::abs(a.x - b.x) < kEps && std::abs(a.y - b.y) < kEps;
    }), pts.end());
    if (pts.size() < 3) {
        out.v = std::move(pts);
        return out;
    }

    std::vector<Vec2> hull(2 * pts.size());
    size_t k = 0;
    // Lower hull.
    for (size_t i = 0; i < pts.size(); ++i) {
        while (k >= 2 && cross(hull[k - 2], hull[k - 1], pts[i]) <= kEps) --k;
        hull[k++] = pts[i];
    }
    // Upper hull.
    const size_t lowerSize = k + 1;
    for (size_t i = pts.size() - 1; i-- > 0;) {
        while (k >= lowerSize && cross(hull[k - 2], hull[k - 1], pts[i]) <= kEps) --k;
        hull[k++] = pts[i];
    }
    hull.resize(k - 1); // last point repeats the first
    out.v = std::move(hull);
    return out;
}

ConvexPoly minkowskiWithBox(const ConvexPoly& shape, double halfW, double halfH) {
    // Sum of a convex shape and a box equals the hull of every vertex plus every box corner.
    std::vector<Vec2> pts;
    pts.reserve(shape.v.size() * 4);
    const Vec2 corners[4] = {{-halfW, -halfH}, {halfW, -halfH}, {halfW, halfH}, {-halfW, halfH}};
    for (const Vec2& p : shape.v) {
        for (const Vec2& c : corners) {
            pts.push_back(add(p, c));
        }
    }
    return convexHull(std::move(pts));
}

ConvexPoly growRect(const AABB& rect, double halfW, double halfH) {
    ConvexPoly out;
    out.v = {
        {rect.minX - halfW, rect.minY - halfH},
        {rect.maxX + halfW, rect.minY - halfH},
        {rect.maxX + halfW, rect.maxY + halfH},
        {rect.minX - halfW, rect.maxY + halfH},
    };
    return out;
}

bool pointInConvex(const ConvexPoly& poly, Vec2 p) {
    const size_t n = poly.v.size();
    if (n < 3) return false;
    for (size_t i = 0; i < n; ++i) {
        const Vec2& a = poly.v[i];
        const Vec2& b = poly.v[(i + 1) % n];
        if (cross(a, b, p) < -kEps) return false;
    }
    return true;
}

SweepHit sweepSegmentConvex(Vec2 a, Vec2 b, const ConvexPoly& poly) {
    SweepHit res;
    const size_t n = poly.v.size();
    if (n < 3) return res;

    double tEnter = 0.0;
    double tExit = 1.0;
    Vec2 enterNormal{};
    bool enterFromEdge = false;
    const Vec2 d = sub(b, a);

    for (size_t i = 0; i < n; ++i) {
        const Vec2& p0 = poly.v[i];
        const Vec2& p1 = poly.v[(i + 1) % n];
        const Vec2 e = sub(p1, p0);
        // Outward normal of a counter-clockwise edge.
        const double len = std::hypot(e.x, e.y);
        if (len < kEps) continue;
        const Vec2 nOut{e.y / len, -e.x / len};

        // Signed distance of a(t) to the edge line: f(t) = f0 + t * df. Inside means f <= 0.
        const double f0 = dot(nOut, sub(a, p0));
        const double df = dot(nOut, d);

        if (std::abs(df) < kEps) {
            if (f0 > kEps) return res; // parallel and outside: no contact
            continue;
        }

        const double tCross = -f0 / df;
        if (df > 0.0) {
            // Moving outward: the segment leaves through this edge.
            tExit = std::min(tExit, tCross);
        } else {
            // Moving inward: the segment enters through this edge.
            if (tCross > tEnter) {
                tEnter = tCross;
                enterNormal = nOut;
                enterFromEdge = true;
            }
        }
        if (tEnter > tExit + kEps) return res;
    }

    if (tEnter > tExit + kEps) return res;

    res.hit = true;
    res.t = std::clamp(tEnter, 0.0, 1.0);
    if (!enterFromEdge) {
        // Started inside every half-plane: already touching at t = 0.
        res.startsInside = true;
        res.t = 0.0;
    } else {
        res.normal = enterNormal;
    }
    return res;
}

ConvexPoly hazardRegion(const AABB& rect, const PlayerSizes& sizes) {
    return growRect(rect, sizes.hazardHalf, sizes.hazardHalf);
}

ConvexPoly solidRegion(const AABB& rect, const PlayerSizes& sizes) {
    return growRect(rect, sizes.solidHalf, sizes.solidHalf);
}

SolidContact classifySolidSweep(Vec2 a, Vec2 b, const ConvexPoly& region) {
    if (pointInConvex(region, a)) return SolidContact::StartsInside;

    SweepHit h = sweepSegmentConvex(a, b, region);
    if (!h.hit) return SolidContact::None;

    // Top face: outward normal points up (y up) and the point is falling.
    constexpr double kMinUpCos = 0.7071; // within 45 degrees of straight up
    const bool falling = (b.y - a.y) < 0.0;
    if (falling && h.normal.y >= kMinUpCos) return SolidContact::Landing;
    return SolidContact::Crash;
}

} // namespace geodan::boarder
