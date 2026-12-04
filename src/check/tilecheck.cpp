#include "check/tilecheck.h"

#include <algorithm>
#include <map>
#include <unordered_map>

#include "check/geometry.h"
#include "gen/world.h"
#include "raster/raster.h"

namespace tc {

int64_t to_tile_units(int64_t world, int64_t tile_origin, int z) {
  int64_t d = world - tile_origin;
  int shift = (kWorldLog2 - 12) - z;  // tile side is 2^(27-z) world units, 4096 tile units
  if (shift <= 0) return d << (-shift);
  int64_t half = int64_t(1) << (shift - 1);
  // Round half up, also for negative values (floor division).
  int64_t v = d + half;
  return v >= 0 ? (v >> shift) : -((-v + (int64_t(1) << shift) - 1) >> shift);
}

namespace {
constexpr int32_t kLo = -kTileBuffer, kHi = kTileExtent + kTileBuffer;

void check_ranges(const TileFeature& f, std::vector<Violation>& out) {
  for (const auto& part : f.parts)
    for (const Point& p : part)
      if (p.x < kLo || p.y < kLo || p.x > kHi || p.y > kHi) {
        out.push_back({"COORD_RANGE", f.id, "point outside the tile buffer"});
        return;
      }
}

void check_part(const TileFeature& f, const std::vector<Point>& part, bool closed, std::vector<Violation>& out) {
  size_t need = closed ? 3 : 2;
  if (part.size() < need) { out.push_back({"TOO_FEW_POINTS", f.id, ""}); return; }
  for (size_t i = 0; i + 1 < part.size(); ++i)
    if (part[i] == part[i + 1]) { out.push_back({"DUP_POINT", f.id, ""}); return; }
  if (closed && part.front() == part.back()) { out.push_back({"DUP_POINT", f.id, "ring repeats its first point"}); return; }
  if (closed && ring_area2(part) == 0) { out.push_back({"ZERO_AREA", f.id, ""}); return; }
  if (self_intersects(part, closed)) out.push_back({"SELF_INTERSECTION", f.id, ""});
}
}  // namespace

std::vector<Violation> check_tile(const Tile& t) {
  std::vector<Violation> out;
  std::vector<const TileFeature*> buildings;
  for (const auto& f : t.features) {
    if (f.parts.empty()) { out.push_back({"TOO_FEW_POINTS", f.id, "no parts"}); continue; }
    check_ranges(f, out);
    bool closed = is_polygon(f.kind);
    for (const auto& part : f.parts) check_part(f, part, closed, out);
    if (closed && ring_area2(f.parts[0]) < 0) out.push_back({"ORIENTATION", f.id, "outer ring must be positive"});
    if (is_line(f.kind) && !(f.width > 0)) out.push_back({"ZERO_WIDTH", f.id, ""});
    if (f.kind == Kind::Building) buildings.push_back(&f);
  }
  // Buildings never overlap in the source, so they may not overlap in a tile.
  std::vector<std::pair<BBox, const TileFeature*>> boxes;
  for (const TileFeature* b : buildings) {
    Feature tmp;
    tmp.parts = b->parts;
    boxes.push_back({bbox_of(tmp), b});
  }
  std::sort(boxes.begin(), boxes.end(), [](const auto& a, const auto& b) { return a.first.x0 < b.first.x0; });
  for (size_t i = 0; i < boxes.size(); ++i) {
    for (size_t j = i + 1; j < boxes.size() && boxes[j].first.x0 < boxes[i].first.x1; ++j) {
      const BBox &a = boxes[i].first, &b = boxes[j].first;
      if (a.y1 <= b.y0 || b.y1 <= a.y0) continue;
      if (polygons_overlap(boxes[i].second->parts[0], boxes[j].second->parts[0]))
        out.push_back({"BUILDING_OVERLAP", boxes[i].second->id, "overlaps " + std::to_string(boxes[j].second->id)});
    }
  }
  return out;
}

std::vector<NodeExpect> expected_nodes(const std::vector<Feature>& source, int z, int x, int y) {
  int64_t side = int64_t(1) << (kWorldLog2 - z);
  int64_t ox = int64_t(x) * side, oy = int64_t(y) * side;
  std::map<uint64_t, NodeExpect> nodes;
  for (const Feature& f : source) {
    if (f.kind != Kind::Road || !visible_at(f, z)) continue;
    const auto& pts = f.parts[0];
    for (int end = 0; end < 2; ++end) {
      uint64_t id = end ? f.node_b : f.node_a;
      if (!id) continue;
      const Point& p = end ? pts.back() : pts.front();
      int64_t tx = to_tile_units(p.x, ox, z), ty = to_tile_units(p.y, oy, z);
      if (tx < 0 || ty < 0 || tx >= kTileExtent || ty >= kTileExtent) continue;
      NodeExpect& e = nodes[id];
      e.node = id;
      e.at = {int32_t(tx), int32_t(ty)};
      e.degree++;
    }
  }
  std::vector<NodeExpect> out;
  for (auto& [id, e] : nodes) if (e.degree >= 2) out.push_back(e);
  return out;
}

std::vector<Violation> check_connectivity(const Tile& t, const std::vector<NodeExpect>& nodes) {
  struct Key {
    size_t operator()(const Point& p) const { return std::hash<int64_t>()((int64_t(p.x) << 32) ^ uint32_t(p.y)); }
  };
  // An endpoint counts as one incidence, an interior vertex as two (a road
  // merged through the node).
  std::unordered_map<Point, int, Key> incidence;
  for (const auto& f : t.features) {
    if (f.kind != Kind::Road) continue;
    for (const auto& part : f.parts)
      for (size_t i = 0; i < part.size(); ++i) incidence[part[i]] += (i == 0 || i + 1 == part.size()) ? 1 : 2;
  }
  std::vector<Violation> out;
  for (const auto& n : nodes) {
    auto it = incidence.find(n.at);
    int have = it == incidence.end() ? 0 : it->second;
    if (have < n.degree)
      out.push_back({"NODE_SPLIT", n.node, "expected " + std::to_string(n.degree) + " road ends, found " + std::to_string(have)});
  }
  return out;
}

}  // namespace tc
