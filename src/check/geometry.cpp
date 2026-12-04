#include "check/geometry.h"

#include <algorithm>

namespace tc {

int orient(Point a, Point b, Point c) {
  int64_t v = (int64_t(b.x) - a.x) * (int64_t(c.y) - a.y) - (int64_t(b.y) - a.y) * (int64_t(c.x) - a.x);
  return (v > 0) - (v < 0);
}

namespace {
bool on_segment(Point a, Point b, Point p) {
  return std::min(a.x, b.x) <= p.x && p.x <= std::max(a.x, b.x) && std::min(a.y, b.y) <= p.y && p.y <= std::max(a.y, b.y);
}
}  // namespace

bool segments_touch(Point a, Point b, Point c, Point d) {
  int o1 = orient(a, b, c), o2 = orient(a, b, d), o3 = orient(c, d, a), o4 = orient(c, d, b);
  if (o1 != o2 && o3 != o4) return true;
  if (o1 == 0 && on_segment(a, b, c)) return true;
  if (o2 == 0 && on_segment(a, b, d)) return true;
  if (o3 == 0 && on_segment(c, d, a)) return true;
  if (o4 == 0 && on_segment(c, d, b)) return true;
  return false;
}

bool segments_cross(Point a, Point b, Point c, Point d) {
  int o1 = orient(a, b, c), o2 = orient(a, b, d), o3 = orient(c, d, a), o4 = orient(c, d, b);
  return o1 * o2 < 0 && o3 * o4 < 0;
}

bool point_strictly_inside(const std::vector<Point>& r, Point p) {
  bool in = false;
  for (size_t i = 0, n = r.size(), j = n - 1; i < n; j = i++) {
    Point a = r[j], b = r[i];
    if (orient(a, b, p) == 0 && on_segment(a, b, p)) return false;
    if ((a.y > p.y) != (b.y > p.y)) {
      // Compare p.x with the crossing x without division.
      int64_t lhs = (int64_t(p.x) - a.x) * (int64_t(b.y) - a.y);
      int64_t rhs = (int64_t(b.x) - a.x) * (int64_t(p.y) - a.y);
      bool left = (b.y > a.y) ? lhs < rhs : lhs > rhs;
      if (left) in = !in;
    }
  }
  return in;
}

bool self_intersects(const std::vector<Point>& pts, bool closed) {
  size_t n = pts.size();
  size_t edges = closed ? n : n - 1;
  for (size_t i = 0; i < edges; ++i) {
    Point a = pts[i], b = pts[(i + 1) % n];
    for (size_t j = i + 1; j < edges; ++j) {
      Point c = pts[j], d = pts[(j + 1) % n];
      bool adjacent = j == i + 1 || (closed && i == 0 && j == edges - 1);
      if (adjacent) {
        // Adjacent edges share one vertex; they may not fold back onto each other.
        Point shared = (j == i + 1) ? b : a;
        Point other1 = (j == i + 1) ? a : b;
        Point other2 = (j == i + 1) ? d : c;
        if (orient(other1, shared, other2) == 0) {
          int64_t dot = (int64_t(other1.x) - shared.x) * (int64_t(other2.x) - shared.x) +
                        (int64_t(other1.y) - shared.y) * (int64_t(other2.y) - shared.y);
          if (dot > 0) return true;
        }
        continue;
      }
      if (segments_touch(a, b, c, d)) return true;
    }
  }
  return false;
}

bool polygons_overlap(const std::vector<Point>& a, const std::vector<Point>& b) {
  for (size_t i = 0; i < a.size(); ++i)
    for (size_t j = 0; j < b.size(); ++j)
      if (segments_cross(a[i], a[(i + 1) % a.size()], b[j], b[(j + 1) % b.size()])) return true;
  for (const Point& p : a) if (point_strictly_inside(b, p)) return true;
  for (const Point& p : b) if (point_strictly_inside(a, p)) return true;
  return false;
}

}  // namespace tc
