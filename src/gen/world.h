// The seeded world generator (docs/SPEC.md section 4).
//
// The world is a 2^27 x 2^27 unit square (about 1,342 km, 1 unit = 1 cm)
// split into an 8192 x 8192 grid of cells. Every feature belongs to exactly
// one cell, and a cell is generated from (seed, cx, cy) alone, so any region
// can be produced without generating the rest of the world.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "feature/feature.h"

namespace tc {

constexpr int kCellLog2 = 14;
constexpr int32_t kCell = 1 << kCellLog2;
constexpr int kGridLog2 = 13;
constexpr int32_t kGrid = 1 << kGridLog2;
constexpr int kWorldLog2 = kCellLog2 + kGridLog2;  // 27
constexpr int32_t kWorld = 1 << kWorldLog2;
constexpr uint64_t kDefaultSeed = 20261204;

enum KindMask : uint32_t {
  kMaskParcel = 1,
  kMaskRiver = 2,
  kMaskBuilding = 4,
  kMaskArterial = 8,
  kMaskLocal = 16,
  kMaskLabel = 32,
  kMaskAll = 63,
};

// A square window of cells. Profiles are windows onto the same world, so the
// dev profile is literally a corner of the full one.
struct Window {
  int32_t cx0 = 0, cy0 = 0, cells = kGrid;
  bool contains(int64_t cx, int64_t cy) const {
    return cx >= cx0 && cy >= cy0 && cx < cx0 + cells && cy < cy0 + cells;
  }
};

struct Profile {
  std::string name;
  Window win;
  bool full_scale = false;
};

// "dev" (64x64 cells), "ci" (512x512) and "full" (8192x8192).
Profile profile_by_name(const std::string& name);

// Feature id layout: cell index (26 bits) << 24 | kind code (4 bits) << 20 | sequence.
enum KindCode : uint64_t { kCodeParcel = 1, kCodeRiver = 2, kCodeBuilding = 3, kCodeArterial = 4, kCodeLocal = 5, kCodeLabel = 6 };
inline uint64_t make_id(uint64_t cell_index, uint64_t code, uint64_t seq) { return (cell_index << 24) | (code << 20) | seq; }
inline uint64_t cell_of_id(uint64_t id) { return id >> 24; }

// Road graph node ids (shared by every road that meets at the node).
uint64_t corner_node(int lx, int ly);
uint64_t junction_node(int cx, int cy, int side, int i);  // side: 0=N 1=S 2=W 3=E
uint64_t interior_node(int cx, int cy, int i, int j);

class World {
 public:
  static constexpr int kRivers = 24;

  explicit World(uint64_t seed = kDefaultSeed) : seed_(seed) {}
  uint64_t seed() const { return seed_; }

  // Urban intensity in [0, 1]; 0 is open country.
  double urban(int cx, int cy) const;
  // Number of interior streets in each direction (1..3).
  int lines(int cx, int cy) const;
  // Absolute coordinate of interior street i (vertical streets give x).
  int32_t line_pos(int cx, int cy, bool vertical, int i) const;

  // Appends the features owned by one cell, restricted to the kinds in mask.
  // Ids do not depend on the mask.
  void cell(int cx, int cy, uint32_t mask, std::vector<Feature>& out) const;

  double river_y(int r, double x) const;
  int32_t river_piece_width(int r, int cx) const;
  int river_owner_row(int r, int cx) const;
  // Appends river r's piece across column cx (owned by river_owner_row).
  void river_piece(int r, int cx, std::vector<Feature>& out) const;
  // True when a rectangle comes within the keep-out distance of any river.
  bool near_river(int64_t x0, int64_t y0, int64_t x1, int64_t y1) const;

 private:
  uint64_t seed_;
  void arterials(int cx, int cy, std::vector<Feature>& out) const;
  void locals(int cx, int cy, std::vector<Feature>& out) const;
  void blocks(int cx, int cy, uint32_t mask, std::vector<Feature>& out) const;
  void labels(int cx, int cy, std::vector<Feature>& out) const;
};

std::string street_name(uint64_t h);
std::string place_name(uint64_t h);

}  // namespace tc
