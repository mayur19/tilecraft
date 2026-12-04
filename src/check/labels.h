// Label checks (docs/SPEC.md section 7.3): no two placed labels overlap, a
// label cut by a tile edge is placed identically in every tile it touches,
// and the engine places nearly as many labels as the slow greedy reference.
#pragma once
#include <cstdint>
#include <vector>

#include "engine/tile.h"
#include "feature/feature.h"

namespace tc {

// A box in global tile units at one zoom (tile index * 4096 + local units).
struct LabelBox {
  uint64_t id = 0;
  int priority = 0;
  int64_t x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};

LabelBox label_box(const Feature& label, int z);
bool boxes_overlap(const LabelBox& a, const LabelBox& b);

// Greedy reference placement: highest priority first (ties by id), keep a
// label when its box overlaps nothing already kept.
std::vector<LabelBox> place_labels_reference(const std::vector<Feature>& labels, int z);

struct LabelReport {
  int64_t placed = 0;
  int64_t overlaps = 0;
  int64_t inconsistent = 0;   // same label, different boxes in different tiles
  bool pass = false;
};

// Checks the labels of a set of tiles at one zoom.
LabelReport check_labels(const std::vector<Tile>& tiles);

}  // namespace tc
