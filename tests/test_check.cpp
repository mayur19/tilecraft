#include <set>

#include "check.h"
#include "check/geometry.h"
#include "check/tilecheck.h"
#include "gen/world.h"

using namespace tc;

namespace {
TileFeature poly(uint64_t id, std::vector<Point> ring, Kind k = Kind::Building) {
  TileFeature f;
  f.id = id;
  f.kind = k;
  f.parts = {std::move(ring)};
  return f;
}
TileFeature road(uint64_t id, std::vector<Point> pts) {
  TileFeature f;
  f.id = id;
  f.kind = Kind::Road;
  f.klass = kLocal;
  f.width = 20;
  f.parts = {std::move(pts)};
  return f;
}
std::set<std::string> codes(const Tile& t) {
  std::set<std::string> s;
  for (auto& v : check_tile(t)) s.insert(v.code);
  return s;
}
Tile tile_of(std::vector<TileFeature> fs) {
  Tile t;
  t.features = std::move(fs);
  return t;
}
}  // namespace

TEST(check_predicates) {
  CHECK(segments_cross({0, 0}, {10, 10}, {0, 10}, {10, 0}));
  CHECK(!segments_cross({0, 0}, {10, 0}, {10, 0}, {20, 5}));  // shared end is a touch, not a cross
  CHECK(segments_touch({0, 0}, {10, 0}, {10, 0}, {20, 5}));
  CHECK(segments_touch({0, 0}, {10, 0}, {5, 0}, {20, 0}));    // collinear overlap
  std::vector<Point> sq{{0, 0}, {10, 0}, {10, 10}, {0, 10}};
  CHECK(point_strictly_inside(sq, {5, 5}));
  CHECK(!point_strictly_inside(sq, {10, 5}));
  CHECK(!point_strictly_inside(sq, {11, 5}));
  CHECK(self_intersects({{0, 0}, {10, 10}, {10, 0}, {0, 10}}, true));
  CHECK(!self_intersects(sq, true));
  CHECK(self_intersects({{0, 0}, {10, 0}, {5, 0}}, false));  // folds back on itself
  CHECK(polygons_overlap(sq, {{5, 5}, {15, 5}, {15, 15}, {5, 15}}));
  CHECK(!polygons_overlap(sq, {{10, 0}, {20, 0}, {20, 10}, {10, 10}}));  // shares an edge only
  CHECK(polygons_overlap(sq, {{2, 2}, {4, 2}, {4, 4}, {2, 4}}));          // contained
}

TEST(check_tile_reports_each_rule) {
  CHECK(codes(tile_of({poly(1, {{0, 0}, {100, 0}, {100, 100}, {0, 100}}), road(2, {{0, 0}, {50, 3}, {90, 0}})})).empty());
  CHECK(codes(tile_of({poly(1, {{0, 0}, {100, 100}, {100, 0}, {0, 50}})})).count("SELF_INTERSECTION"));
  CHECK(codes(tile_of({poly(1, {{0, 0}, {0, 100}, {100, 100}, {100, 0}})})).count("ORIENTATION"));
  CHECK(codes(tile_of({poly(1, {{0, 0}, {100, 0}, {100, 0}, {100, 100}, {0, 100}})})).count("DUP_POINT"));
  CHECK(codes(tile_of({poly(1, {{0, 0}, {100, 0}, {200, 0}})})).count("ZERO_AREA"));
  CHECK(codes(tile_of({poly(1, {{0, 0}, {5000, 0}, {5000, 10}, {0, 10}})})).count("COORD_RANGE"));
  CHECK(codes(tile_of({road(1, {{5, 5}})})).count("TOO_FEW_POINTS"));
  auto overlap = codes(tile_of({poly(1, {{0, 0}, {100, 0}, {100, 100}, {0, 100}}),
                                poly(2, {{50, 50}, {150, 50}, {150, 150}, {50, 150}})}));
  CHECK(overlap.count("BUILDING_OVERLAP"));
  auto touching = codes(tile_of({poly(1, {{0, 0}, {100, 0}, {100, 100}, {0, 100}}),
                                 poly(2, {{100, 0}, {200, 0}, {200, 100}, {100, 100}})}));
  CHECK(touching.empty());
}

TEST(check_connectivity_counts_road_ends) {
  std::vector<NodeExpect> nodes{{42, {100, 100}, 3}};
  Tile good = tile_of({road(1, {{0, 100}, {100, 100}}), road(2, {{100, 100}, {200, 100}}), road(3, {{100, 100}, {100, 300}})});
  CHECK(check_connectivity(good, nodes).empty());
  Tile split = tile_of({road(1, {{0, 100}, {100, 100}}), road(2, {{101, 100}, {200, 100}}), road(3, {{100, 100}, {100, 300}})});
  CHECK_EQ(check_connectivity(split, nodes).size(), size_t(1));
  Tile merged = tile_of({road(1, {{0, 100}, {100, 100}, {200, 100}}), road(3, {{100, 100}, {100, 300}})});
  CHECK(check_connectivity(merged, nodes).empty());
}

TEST(check_tile_unit_rounding) {
  CHECK_EQ(to_tile_units(1234, 0, 15), int64_t(1234));
  CHECK_EQ(to_tile_units(1234, 0, 16), int64_t(2468));
  CHECK_EQ(to_tile_units(3, 0, 14), int64_t(2));    // 1.5 rounds up
  CHECK_EQ(to_tile_units(-3, 0, 14), int64_t(-1));  // -1.5 rounds up too
  CHECK_EQ(to_tile_units(5, 0, 13), int64_t(1));    // 1.25 -> 1
  CHECK_EQ(to_tile_units(kWorld, 0, 0), int64_t(kTileExtent));
}

TEST(check_expected_nodes_from_generated_streets) {
  World w;
  Profile p = profile_by_name("dev");
  int cx = p.win.cx0 + 40, cy = p.win.cy0 + 40;
  std::vector<Feature> fs;
  for (int dy = -1; dy <= 1; ++dy)
    for (int dx = -1; dx <= 1; ++dx) w.cell(cx + dx, cy + dy, kMaskArterial | kMaskLocal, fs);
  CHECK(w.lines(cx, cy) >= 1);
  Point at{w.line_pos(cx, cy, true, 0), w.line_pos(cx, cy, false, 0)};
  int z = 16;
  int64_t side = int64_t(1) << (kWorldLog2 - z);
  auto nodes = expected_nodes(fs, z, int(at.x / side), int(at.y / side));
  bool found = false;
  for (auto& n : nodes)
    if (n.node == interior_node(cx, cy, 0, 0)) { found = true; CHECK_EQ(n.degree, 4); }
  CHECK(found);
}
