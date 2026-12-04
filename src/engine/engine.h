// The tile engine. Almost everything here is still to be built: each entry
// point throws NotImplemented naming its task in docs/TASKS.md.
#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "engine/tile.h"
#include "gen/world.h"

namespace tc {

// One change to the live map (SPEC section 8).
struct Edit {
  enum class Op { Insert, Replace, Delete };
  Op op = Op::Replace;
  uint64_t feature_id = 0;
  Feature after;  // unused for Delete
};

struct EngineOptions {
  std::string store_dir;
  int threads = 4;
};

// Writes the on-disk feature store for a profile (TC-1301).
void build_store(const World& world, const Profile& profile, const std::string& dir);

// Spatial index over the store (TC-201 build, TC-205 query).
class SpatialIndex {
 public:
  static SpatialIndex build(const std::string& store_dir);
  std::vector<uint64_t> query(int64_t x0, int64_t y0, int64_t x1, int64_t y1, uint32_t kind_mask) const;
};

// Clips a feature to a tile plus buffer (TC-301).
std::vector<TileFeature> clip_to_tile(const Feature& f, int z, int x, int y);

// Simplifies a line or ring to the tolerance of SPEC 5.4 (TC-401), keeping
// graph nodes and topology.
std::vector<Point> simplify(const std::vector<Point>& pts, bool closed, double tolerance);

// Tile wire format (TC-501 encode, TC-502 decode).
std::string encode_tile(const Tile& t);
Tile decode_tile(std::string_view bytes);

// Collision-free label placement consistent across tile edges (TC-601).
std::vector<PlacedLabel> place_labels(const std::vector<Feature>& labels, int z, int x, int y);

class Engine {
 public:
  explicit Engine(EngineOptions opt) : opt_(std::move(opt)) {}
  // The full pipeline: index query, clip, simplify, merge, label (TC-310).
  Tile render_tile(int z, int x, int y);
  // Applies an edit so it is visible in every affected tile (TC-901).
  void apply_edit(const Edit& e);

 private:
  EngineOptions opt_;
};

}  // namespace tc
