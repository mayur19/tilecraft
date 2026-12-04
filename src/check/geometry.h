// Exact integer geometry predicates used by the checkers.
#pragma once
#include <cstdint>
#include <vector>

#include "feature/feature.h"

namespace tc {

// Sign of the cross product (b - a) x (c - a): 1, 0 or -1.
int orient(Point a, Point b, Point c);
// True when closed segments ab and cd share at least one point.
bool segments_touch(Point a, Point b, Point c, Point d);
// True when segments ab and cd cross at a single interior point of both.
bool segments_cross(Point a, Point b, Point c, Point d);
// Strict containment (points on the boundary are outside).
bool point_strictly_inside(const std::vector<Point>& ring, Point p);
// Non-adjacent edges of a closed ring or open line touching.
bool self_intersects(const std::vector<Point>& pts, bool closed);
// Interiors of two simple polygons overlap.
bool polygons_overlap(const std::vector<Point>& a, const std::vector<Point>& b);

}  // namespace tc
