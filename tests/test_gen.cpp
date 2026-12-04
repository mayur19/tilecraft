#include <map>
#include <set>

#include "check.h"
#include "check/geometry.h"
#include "common/crc32.h"
#include "feature/codec.h"
#include "gen/world.h"

using namespace tc;

namespace {
const Profile kDev = profile_by_name("dev");

std::vector<Feature> region(const World& w, int cx0, int cy0, int n, uint32_t mask = kMaskAll) {
  std::vector<Feature> out;
  for (int cy = cy0; cy < cy0 + n; ++cy)
    for (int cx = cx0; cx < cx0 + n; ++cx) w.cell(cx, cy, mask, out);
  return out;
}

double seg_dist2(Point p, Point a, Point b) {
  double dx = b.x - a.x, dy = b.y - a.y, ex = p.x - a.x, ey = p.y - a.y;
  double l2 = dx * dx + dy * dy, t = l2 > 0 ? (ex * dx + ey * dy) / l2 : 0;
  t = t < 0 ? 0 : (t > 1 ? 1 : t);
  double cx = ex - t * dx, cy = ey - t * dy;
  return cx * cx + cy * cy;
}
}  // namespace

TEST(gen_is_deterministic_and_cells_are_independent) {
  World a, b;
  std::vector<Feature> one, two;
  a.cell(kDev.win.cx0 + 5, kDev.win.cy0 + 9, kMaskAll, one);
  // Generate other cells first: must not change anything.
  std::vector<Feature> noise = region(b, kDev.win.cx0, kDev.win.cy0, 4);
  b.cell(kDev.win.cx0 + 5, kDev.win.cy0 + 9, kMaskAll, two);
  CHECK(one == two);
  CHECK(!noise.empty());
}

TEST(gen_ids_do_not_depend_on_the_kind_mask) {
  World w;
  int cx = kDev.win.cx0 + 20, cy = kDev.win.cy0 + 20;
  std::vector<Feature> all, only;
  w.cell(cx, cy, kMaskAll, all);
  w.cell(cx, cy, kMaskBuilding, only);
  std::vector<Feature> filtered;
  for (auto& f : all) if (f.kind == Kind::Building) filtered.push_back(f);
  CHECK(!only.empty());
  CHECK(filtered == only);
}

TEST(gen_features_are_well_formed) {
  World w;
  auto fs = region(w, kDev.win.cx0, kDev.win.cy0, 12);
  std::set<uint64_t> ids;
  for (auto& f : fs) {
    std::string why = validate_feature(f);
    if (!why.empty()) { CHECK_EQ(why, std::string("")); break; }
    CHECK(ids.insert(f.id).second);
    if (is_polygon(f.kind)) CHECK(!self_intersects(f.parts[0], true));
    if (is_line(f.kind)) CHECK(!self_intersects(f.parts[0], false));
  }
}

TEST(gen_road_network_is_connected_across_cells) {
  World w;
  // Every node must sit at one position, and every street end must meet
  // an arterial or another street.
  int cx0 = kDev.win.cx0 + 10, cy0 = kDev.win.cy0 + 10, n = 6;
  auto fs = region(w, cx0, cy0, n, kMaskArterial | kMaskLocal);
  std::map<uint64_t, Point> pos;
  std::map<uint64_t, int> degree;
  bool consistent = true;
  for (auto& f : fs) {
    const auto& pts = f.parts[0];
    for (int end = 0; end < 2; ++end) {
      uint64_t id = end ? f.node_b : f.node_a;
      Point p = end ? pts.back() : pts.front();
      auto [it, fresh] = pos.emplace(id, p);
      if (!fresh && !(it->second == p)) consistent = false;
      degree[id]++;
    }
  }
  CHECK(consistent);
  // Interior nodes meet four streets; junctions on an arterial meet three
  // roads; corners meet four arterials. Only check nodes away from the edge
  // of the generated region.
  int64_t lo_x = int64_t(cx0 + 1) * kCell, hi_x = int64_t(cx0 + n - 1) * kCell;
  int64_t lo_y = int64_t(cy0 + 1) * kCell, hi_y = int64_t(cy0 + n - 1) * kCell;
  int checked = 0, bad = 0;
  for (auto& [id, p] : pos) {
    if (p.x <= lo_x || p.x >= hi_x || p.y <= lo_y || p.y >= hi_y) continue;
    int kind = int(id >> 60);
    int want = kind == 2 ? 3 : 4;
    ++checked;
    if (degree[id] != want) ++bad;
  }
  CHECK(checked > 150);
  CHECK_EQ(bad, 0);
}

TEST(gen_rivers_are_continuous_and_buildings_stay_dry) {
  World w;
  for (int r = 0; r < World::kRivers; ++r) {
    std::vector<Feature> a, b;
    w.river_piece(r, 1000, a);
    w.river_piece(r, 1001, b);
    CHECK(a[0].parts[0].back() == b[0].parts[0].front());
  }
  // The dev window has a river running through it.
  auto fs = region(w, kDev.win.cx0, kDev.win.cy0, kDev.win.cells, kMaskRiver | kMaskBuilding | kMaskParcel);
  std::vector<const Feature*> rivers;
  for (auto& f : fs) if (f.kind == Kind::River) rivers.push_back(&f);
  CHECK(!rivers.empty());
  int wet = 0;
  for (auto& f : fs) {
    if (!is_polygon(f.kind)) continue;
    for (const Feature* rv : rivers) {
      const auto& line = rv->parts[0];
      double half = rv->width / 2.0;
      if (f.parts[0][0].x < line.front().x - 20000 || f.parts[0][0].x > line.back().x + 20000) continue;
      for (const Point& p : f.parts[0])
        for (size_t k = 0; k + 1 < line.size(); ++k)
          if (seg_dist2(p, line[k], line[k + 1]) < half * half) ++wet;
    }
  }
  CHECK_EQ(wet, 0);
}

TEST(gen_buildings_never_overlap) {
  World w;
  auto fs = region(w, kDev.win.cx0 + 30, kDev.win.cy0 + 30, 3, kMaskBuilding);
  CHECK(fs.size() > 200);
  int overlaps = 0;
  for (size_t i = 0; i < fs.size(); ++i) {
    BBox a = bbox_of(fs[i]);
    for (size_t j = i + 1; j < fs.size(); ++j) {
      BBox b = bbox_of(fs[j]);
      if (a.x1 < b.x0 || b.x1 < a.x0 || a.y1 < b.y0 || b.y1 < a.y0) continue;
      if (polygons_overlap(fs[i].parts[0], fs[j].parts[0])) ++overlaps;
    }
  }
  CHECK_EQ(overlaps, 0);
}

// Pinned output of the dev profile. If this changes, every reference raster
// and every recorded result changes with it: bump the format version instead.
TEST(gen_dev_profile_is_pinned) {
  World w;
  uint64_t h = 0xcbf29ce484222325ull, n = 0;
  std::vector<Feature> buf;
  for (int r = 0; r < kDev.win.cells; ++r)
    for (int c = 0; c < kDev.win.cells; ++c) {
      buf.clear();
      w.cell(kDev.win.cx0 + c, kDev.win.cy0 + r, kMaskAll, buf);
      n += buf.size();
      h = fnv1a(encode_block(buf), h);
    }
  CHECK_EQ(n, uint64_t(683711));
  CHECK_EQ(h, uint64_t(0xad5665b78ca1ff1cull));
}
