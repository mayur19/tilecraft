// The source feature model (docs/SPEC.md section 2). Coordinates are integer
// world units: 1 unit = 1 cm, world square = 2^27 units, y grows southwards.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace tc {

struct Point {
  int32_t x = 0, y = 0;
  friend bool operator==(const Point&, const Point&) = default;
};

enum class Kind : uint8_t { Parcel = 1, River = 2, Building = 3, Road = 4, Label = 5 };
enum RoadClass : uint8_t { kArterial = 1, kLocal = 2 };
enum LabelClass : uint8_t { kStreetLabel = 1, kPlaceLabel = 2 };

struct Feature {
  uint64_t id = 0;
  Kind kind = Kind::Parcel;
  uint8_t klass = 0;     // RoadClass for roads, LabelClass for labels, 0 otherwise
  uint32_t width = 0;    // stroke width in world units for roads and rivers; priority for labels
  uint64_t node_a = 0;   // roads: graph node at the first point (0 = none)
  uint64_t node_b = 0;   // roads: graph node at the last point
  std::string name;      // labels only
  std::vector<std::vector<Point>> parts;  // polygon rings, line parts, or one point for labels

  friend bool operator==(const Feature&, const Feature&) = default;
};

const char* kind_name(Kind k);
bool is_polygon(Kind k);
bool is_line(Kind k);

// Twice the signed area. Outer rings are positive (clockwise on screen).
int64_t ring_area2(const std::vector<Point>& ring);

struct BBox {
  int64_t x0, y0, x1, y1;
};
BBox bbox_of(const Feature& f);

// Painter order shared by every renderer: parcels, rivers, buildings, local
// roads, arterial roads; ties broken by id.
int paint_rank(const Feature& f);

}  // namespace tc
