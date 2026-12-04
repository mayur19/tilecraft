// A deliberately naive "tile" built by quantising source features without
// clipping, simplifying, merging or labelling. It is not part of the engine;
// it exists so the checkers have something real to grade and so the numbers
// in the README show what doing nothing clever gets you.
#pragma once
#include <vector>

#include "engine/tile.h"
#include "raster/raster.h"

namespace tc {

Tile baseline_tile(const std::vector<Feature>& source, int z, int x, int y);

// Renders a tile's own geometry with the reference rasteriser.
Image render_tile_features(const Tile& t);

}  // namespace tc
