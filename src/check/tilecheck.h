// Geometry validity checks run on every tile (docs/SPEC.md section 7.1).
#pragma once
#include <string>
#include <vector>

#include "engine/tile.h"

namespace tc {

struct Violation {
  std::string code;
  uint64_t id = 0;
  std::string detail;
};

std::vector<Violation> check_tile(const Tile& t);

// A road graph node that the tile must keep connected: every road that meets
// at the node in the source must still meet at exactly this tile point.
struct NodeExpect {
  uint64_t node = 0;
  Point at;
  int degree = 0;
};

// Expected nodes for a tile, computed from the source features.
std::vector<NodeExpect> expected_nodes(const std::vector<Feature>& source, int z, int x, int y);

std::vector<Violation> check_connectivity(const Tile& t, const std::vector<NodeExpect>& nodes);

}  // namespace tc
