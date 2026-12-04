#include "engine/engine.h"

#include "common/notimpl.h"

namespace tc {

void build_store(const World&, const Profile&, const std::string&) {
  not_implemented("TC-1301", "on-disk feature store");
}

SpatialIndex SpatialIndex::build(const std::string&) { not_implemented("TC-201", "spatial index build"); }

std::vector<uint64_t> SpatialIndex::query(int64_t, int64_t, int64_t, int64_t, uint32_t) const {
  not_implemented("TC-205", "spatial index query");
}

std::vector<TileFeature> clip_to_tile(const Feature&, int, int, int) { not_implemented("TC-301", "tile clipping"); }

std::vector<Point> simplify(const std::vector<Point>&, bool, double) {
  not_implemented("TC-401", "topology-preserving simplification");
}

std::string encode_tile(const Tile&) { not_implemented("TC-501", "tile encoder"); }

Tile decode_tile(std::string_view) { not_implemented("TC-502", "tile decoder"); }

std::vector<PlacedLabel> place_labels(const std::vector<Feature>&, int, int, int) {
  not_implemented("TC-601", "label placement");
}

Tile Engine::render_tile(int, int, int) { not_implemented("TC-310", "tile pipeline"); }

void Engine::apply_edit(const Edit&) { not_implemented("TC-901", "live edits"); }

}  // namespace tc
