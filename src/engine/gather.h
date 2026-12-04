// Collects the source features a tile needs straight from the generator.
// This is how the reference side of every check gets its input; it is far
// too slow to serve tiles, which is the engine's job.
#pragma once
#include <vector>

#include "feature/feature.h"
#include "gen/world.h"

namespace tc {

// Non-label features visible at z whose bounds reach the tile plus buffer.
std::vector<Feature> gather_tile_source(const World& world, const Window& win, int z, int x, int y);

// Label features (visible at z) owned by cells in a tile range.
std::vector<Feature> gather_labels(const World& world, const Window& win, int z, int tx0, int ty0, int tx1, int ty1);

}  // namespace tc
