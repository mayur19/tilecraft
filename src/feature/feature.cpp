#include "feature/feature.h"

#include <algorithm>
#include <limits>

namespace tc {

const char* kind_name(Kind k) {
  switch (k) {
    case Kind::Parcel: return "parcel";
    case Kind::River: return "river";
    case Kind::Building: return "building";
    case Kind::Road: return "road";
    case Kind::Label: return "label";
  }
  return "?";
}

bool is_polygon(Kind k) { return k == Kind::Parcel || k == Kind::Building; }
bool is_line(Kind k) { return k == Kind::River || k == Kind::Road; }

int64_t ring_area2(const std::vector<Point>& r) {
  int64_t s = 0;
  for (size_t i = 0, n = r.size(); i < n; ++i) {
    const Point& a = r[i];
    const Point& b = r[(i + 1) % n];
    s += int64_t(a.x) * b.y - int64_t(b.x) * a.y;
  }
  return s;
}

BBox bbox_of(const Feature& f) {
  BBox b{std::numeric_limits<int64_t>::max(), std::numeric_limits<int64_t>::max(),
         std::numeric_limits<int64_t>::min(), std::numeric_limits<int64_t>::min()};
  for (const auto& part : f.parts)
    for (const Point& p : part) {
      b.x0 = std::min<int64_t>(b.x0, p.x); b.y0 = std::min<int64_t>(b.y0, p.y);
      b.x1 = std::max<int64_t>(b.x1, p.x); b.y1 = std::max<int64_t>(b.y1, p.y);
    }
  return b;
}

int paint_rank(const Feature& f) {
  switch (f.kind) {
    case Kind::Parcel: return 0;
    case Kind::River: return 1;
    case Kind::Building: return 2;
    case Kind::Road: return f.klass == kArterial ? 4 : 3;
    case Kind::Label: return 5;
  }
  return 6;
}

}  // namespace tc
