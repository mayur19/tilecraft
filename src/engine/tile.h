// The decoded vector tile (docs/SPEC.md section 5). Coordinates are tile
// units: 4096 per tile side, with a 256-unit buffer on every side.
#pragma once
#include <cstdint>
#include <vector>

#include "feature/feature.h"

namespace tc {

constexpr int32_t kTileExtent = 4096;  // tile units per tile side
constexpr int32_t kTileBuffer = 256;

struct TileFeature {
  uint64_t id = 0;     // source feature id (merged features keep the lowest id)
  Kind kind = Kind::Parcel;
  uint8_t klass = 0;
  double width = 0;    // stroke width in tile units
  std::vector<std::vector<Point>> parts;
};

// A placed label: its anchor and box in tile units.
struct PlacedLabel {
  uint64_t id = 0;
  int priority = 0;
  Point anchor;
  int32_t x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};

struct Tile {
  int z = 0, x = 0, y = 0;
  std::vector<TileFeature> features;
  std::vector<PlacedLabel> labels;
};

// World coordinate -> tile unit, using the exact rounding rule of SPEC 5.2.
int64_t to_tile_units(int64_t world, int64_t tile_origin, int z);

}  // namespace tc
