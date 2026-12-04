#include "gen/world.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <stdexcept>

#include "common/rng.h"

namespace tc {

namespace {
constexpr int32_t kArterialWidth = 1600;  // 16 m
constexpr int32_t kLocalWidth = 800;      // 8 m
constexpr int32_t kEdgeMargin = 900;      // parcel clearance from an arterial (cell edge)
constexpr int32_t kStreetMargin = 500;    // parcel clearance from a local street
constexpr int32_t kRiverKeepOut = 3000;   // extra clearance around rivers
constexpr double kAmp0 = 1048576.0, kAmp1 = 131072.0, kAmp2 = 16384.0;

inline double smooth(double f) { return f * f * (3.0 - 2.0 * f); }

inline uint64_t cell_index(int cx, int cy) { return uint64_t(cy) * kGrid + uint64_t(cx); }

Feature road(uint64_t id, uint8_t klass, uint32_t width, uint64_t a, uint64_t b, std::vector<Point> pts) {
  Feature f;
  f.id = id;
  f.kind = Kind::Road;
  f.klass = klass;
  f.width = width;
  f.node_a = a;
  f.node_b = b;
  f.parts.push_back(std::move(pts));
  return f;
}

// A street segment between two nodes on the same axis, with small sideways
// wiggles so that simplification has real work to do.
std::vector<Point> wiggle(Point a, Point b, Rng& r) {
  std::vector<Point> pts{a};
  int64_t len = int64_t(std::abs(b.x - a.x)) + std::abs(b.y - a.y);
  int pieces = 3 + int(r.below(4));
  int32_t amp = int32_t(std::min<int64_t>(150, len / 40));
  for (int k = 1; k < pieces; ++k) {
    Point p{int32_t(a.x + (int64_t(b.x) - a.x) * k / pieces), int32_t(a.y + (int64_t(b.y) - a.y) * k / pieces)};
    int32_t o = amp > 0 ? r.range(-amp, amp) : 0;
    if (a.x == b.x) p.x += o; else p.y += o;
    pts.push_back(p);
  }
  pts.push_back(b);
  return pts;
}

struct EdgePt {
  int32_t pos;
  uint64_t node;
};
}  // namespace

Profile profile_by_name(const std::string& name) {
  if (name == "dev") return {"dev", {6592, 5568, 64}, false};
  if (name == "ci") return {"ci", {6368, 5344, 512}, false};
  if (name == "full") return {"full", {0, 0, kGrid}, true};
  throw std::invalid_argument("unknown profile: " + name + " (use dev, ci or full)");
}

uint64_t corner_node(int lx, int ly) { return (3ull << 60) | (uint64_t(ly) * (kGrid + 1) + uint64_t(lx)); }
uint64_t junction_node(int cx, int cy, int side, int i) {
  return (2ull << 60) | (cell_index(cx, cy) << 8) | (uint64_t(side) << 4) | uint64_t(i);
}
uint64_t interior_node(int cx, int cy, int i, int j) {
  return (1ull << 60) | (cell_index(cx, cy) << 8) | (uint64_t(i) << 4) | uint64_t(j);
}

double World::urban(int cx, int cy) const {
  static constexpr std::array<int, 3> kSpacing = {512, 128, 32};
  static constexpr std::array<double, 3> kWeight = {0.5, 0.3, 0.2};
  double v = 0;
  for (int o = 0; o < 3; ++o) {
    int s = kSpacing[o];
    int lx = cx / s, ly = cy / s;
    double fx = smooth((double(cx % s) + 0.5) / s), fy = smooth((double(cy % s) + 0.5) / s);
    double a = unit_of(hash(seed_, 0x55, o, lx, ly)), b = unit_of(hash(seed_, 0x55, o, lx + 1, ly));
    double c = unit_of(hash(seed_, 0x55, o, lx, ly + 1)), d = unit_of(hash(seed_, 0x55, o, lx + 1, ly + 1));
    double top = a + (b - a) * fx, bot = c + (d - c) * fx;
    v += kWeight[o] * (top + (bot - top) * fy);
  }
  double u = (v - 0.55) / 0.25;
  return u < 0 ? 0 : (u > 1 ? 1 : u);
}

int World::lines(int cx, int cy) const { return 1 + int(urban(cx, cy) * 2.999); }

int32_t World::line_pos(int cx, int cy, bool vertical, int i) const {
  int n = lines(cx, cy);
  double j = (unit_of(hash(seed_, vertical ? 0x56 : 0x48, cx, cy, i)) - 0.5) * 0.4;
  int32_t off = int32_t((double(i + 1) + j) / double(n + 1) * kCell);
  // Streets from neighbouring cells meet the shared edge at points of
  // opposite parity, so two junctions can never land on the same spot.
  int parity = vertical ? (cy & 1) : (cx & 1);
  if ((off & 1) != parity) off += 1;
  return (vertical ? cx : cy) * kCell + off;
}

double World::river_y(int r, double x) const {
  static constexpr std::array<double, 3> kLattice = {8388608.0, 1048576.0, 131072.0};
  static constexpr std::array<double, 3> kAmp = {kAmp0, kAmp1, kAmp2};
  double y = (double(r) + 0.5) * double(kWorld) / kRivers;
  for (int o = 0; o < 3; ++o) {
    double L = kLattice[o];
    int64_t i = int64_t(x / L);
    double f = smooth((x - double(i) * L) / L);
    double a = unit_of(hash(seed_, 0x52, r, o, i)), b = unit_of(hash(seed_, 0x52, r, o, i + 1));
    y += kAmp[o] * (2.0 * (a + (b - a) * f) - 1.0);
  }
  return std::clamp(y, 0.0, double(kWorld - 1));
}

int32_t World::river_piece_width(int r, int cx) const {
  double x = double(cx) * kCell;
  double L = 524288.0;
  int64_t i = int64_t(x / L);
  double f = smooth((x - double(i) * L) / L);
  double a = unit_of(hash(seed_, 0x57, r, i)), b = unit_of(hash(seed_, 0x57, r, i + 1));
  return 2000 + int32_t(13000.0 * (a + (b - a) * f));
}

int World::river_owner_row(int r, int cx) const { return int(river_y(r, double(cx) * kCell)) / kCell; }

void World::river_piece(int r, int cx, std::vector<Feature>& out) const {
  int row = river_owner_row(r, cx);
  Feature f;
  f.id = make_id(cell_index(cx, row), kCodeRiver, uint64_t(r));
  f.kind = Kind::River;
  f.width = uint32_t(river_piece_width(r, cx));
  std::vector<Point> pts;
  for (int k = 0; k <= 8; ++k) {
    int32_t x = cx * kCell + k * (kCell / 8);
    pts.push_back({x, int32_t(river_y(r, double(x)))});
  }
  f.parts.push_back(std::move(pts));
  out.push_back(std::move(f));
}

bool World::near_river(int64_t x0, int64_t y0, int64_t x1, int64_t y1) const {
  const double reach = kAmp0 + kAmp1 + kAmp2 + 20000.0;
  for (int r = 0; r < kRivers; ++r) {
    double base = (double(r) + 0.5) * double(kWorld) / kRivers;
    if (base + reach < double(y0) || base - reach > double(y1)) continue;
    for (int64_t x = x0;; x += 1000) {
      if (x > x1) x = x1;
      double y = river_y(r, double(x));
      double half = river_piece_width(r, int(x / kCell)) / 2.0;
      double d = std::max({double(y0) - y, y - double(y1), 0.0});
      if (d < half + kRiverKeepOut) return true;
      if (x == x1) break;
    }
  }
  return false;
}

void World::arterials(int cx, int cy, std::vector<Feature>& out) const {
  const int32_t x0 = cx * kCell, y0 = cy * kCell;
  const uint64_t ci = cell_index(cx, cy);
  uint64_t seq = 0;
  auto emit = [&](std::vector<EdgePt> pts, bool horizontal, int32_t fixed) {
    std::sort(pts.begin(), pts.end(), [](const EdgePt& a, const EdgePt& b) { return a.pos < b.pos; });
    for (size_t k = 0; k + 1 < pts.size(); ++k) {
      Point a = horizontal ? Point{pts[k].pos, fixed} : Point{fixed, pts[k].pos};
      Point b = horizontal ? Point{pts[k + 1].pos, fixed} : Point{fixed, pts[k + 1].pos};
      out.push_back(road(make_id(ci, kCodeArterial, seq++), kArterial, kArterialWidth, pts[k].node, pts[k + 1].node, {a, b}));
    }
  };
  auto vlines = [&](int ax, int ay, int side, std::vector<EdgePt>& pts) {
    for (int i = 0, n = lines(ax, ay); i < n; ++i) pts.push_back({line_pos(ax, ay, true, i), junction_node(ax, ay, side, i)});
  };
  auto hlines = [&](int ax, int ay, int side, std::vector<EdgePt>& pts) {
    for (int j = 0, n = lines(ax, ay); j < n; ++j) pts.push_back({line_pos(ax, ay, false, j), junction_node(ax, ay, side, j)});
  };

  std::vector<EdgePt> north{{x0, corner_node(cx, cy)}, {x0 + kCell, corner_node(cx + 1, cy)}};
  vlines(cx, cy, 0, north);
  if (cy > 0) vlines(cx, cy - 1, 1, north);
  emit(north, true, y0);

  std::vector<EdgePt> west{{y0, corner_node(cx, cy)}, {y0 + kCell, corner_node(cx, cy + 1)}};
  hlines(cx, cy, 2, west);
  if (cx > 0) hlines(cx - 1, cy, 3, west);
  emit(west, false, x0);

  if (cx == kGrid - 1) {
    std::vector<EdgePt> east{{y0, corner_node(cx + 1, cy)}, {y0 + kCell, corner_node(cx + 1, cy + 1)}};
    hlines(cx, cy, 3, east);
    emit(east, false, x0 + kCell);
  }
  if (cy == kGrid - 1) {
    std::vector<EdgePt> south{{x0, corner_node(cx, cy + 1)}, {x0 + kCell, corner_node(cx + 1, cy + 1)}};
    vlines(cx, cy, 1, south);
    emit(south, true, y0 + kCell);
  }
}

void World::locals(int cx, int cy, std::vector<Feature>& out) const {
  const int32_t x0 = cx * kCell, y0 = cy * kCell;
  const uint64_t ci = cell_index(cx, cy);
  const int n = lines(cx, cy);
  std::array<int32_t, 5> X{}, Y{};
  for (int i = 0; i < n; ++i) { X[i] = line_pos(cx, cy, true, i); Y[i] = line_pos(cx, cy, false, i); }
  uint64_t seq = 0;
  for (int vertical = 1; vertical >= 0; --vertical) {
    for (int i = 0; i < n; ++i) {
      std::vector<Point> nodes;
      std::vector<uint64_t> ids;
      if (vertical) {
        nodes.push_back({X[i], y0}); ids.push_back(junction_node(cx, cy, 0, i));
        for (int j = 0; j < n; ++j) { nodes.push_back({X[i], Y[j]}); ids.push_back(interior_node(cx, cy, i, j)); }
        nodes.push_back({X[i], y0 + kCell}); ids.push_back(junction_node(cx, cy, 1, i));
      } else {
        nodes.push_back({x0, Y[i]}); ids.push_back(junction_node(cx, cy, 2, i));
        for (int j = 0; j < n; ++j) { nodes.push_back({X[j], Y[i]}); ids.push_back(interior_node(cx, cy, j, i)); }
        nodes.push_back({x0 + kCell, Y[i]}); ids.push_back(junction_node(cx, cy, 3, i));
      }
      for (size_t k = 0; k + 1 < nodes.size(); ++k) {
        Rng r(hash(seed_, 0x57, ci, vertical, i, k));
        out.push_back(road(make_id(ci, kCodeLocal, seq++), kLocal, kLocalWidth, ids[k], ids[k + 1], wiggle(nodes[k], nodes[k + 1], r)));
      }
    }
  }
}

void World::blocks(int cx, int cy, uint32_t mask, std::vector<Feature>& out) const {
  const int32_t x0 = cx * kCell, y0 = cy * kCell;
  const uint64_t ci = cell_index(cx, cy);
  const int n = lines(cx, cy);
  const double u = urban(cx, cy);
  std::array<int32_t, 7> X{}, Y{};
  X[0] = x0; Y[0] = y0;
  for (int i = 0; i < n; ++i) { X[i + 1] = line_pos(cx, cy, true, i); Y[i + 1] = line_pos(cx, cy, false, i); }
  X[n + 1] = x0 + kCell; Y[n + 1] = y0 + kCell;

  const int32_t lot = 900 + int32_t(2100.0 * (1.0 - u));
  const double build_p = 0.25 + 0.7 * u;
  uint64_t pseq = 0, bseq = 0;
  for (int bj = 0; bj <= n; ++bj) {
    for (int bi = 0; bi <= n; ++bi) {
      int32_t px0 = X[bi] + (bi == 0 ? kEdgeMargin : kStreetMargin);
      int32_t px1 = X[bi + 1] - (bi == n ? kEdgeMargin : kStreetMargin);
      int32_t py0 = Y[bj] + (bj == 0 ? kEdgeMargin : kStreetMargin);
      int32_t py1 = Y[bj + 1] - (bj == n ? kEdgeMargin : kStreetMargin);
      if (px1 - px0 < 1000 || py1 - py0 < 1000) continue;
      if (near_river(px0, py0, px1, py1)) continue;
      if (mask & kMaskParcel) {
        Feature p;
        p.id = make_id(ci, kCodeParcel, pseq++);
        p.kind = Kind::Parcel;
        p.parts.push_back({{px0, py0}, {px1, py0}, {px1, py1}, {px0, py1}});
        out.push_back(std::move(p));
      }
      if (!(mask & kMaskBuilding)) continue;
      Rng r(hash(seed_, 0x42, ci, bi, bj));
      int a = std::clamp((px1 - px0) / lot, 1, 12), b = std::clamp((py1 - py0) / lot, 1, 12);
      int32_t lw = (px1 - px0) / a, lh = (py1 - py0) / b;
      for (int lj = 0; lj < b; ++lj) {
        for (int li = 0; li < a; ++li) {
          if (!r.chance(build_p)) continue;
          int32_t bw = int32_t(lw * (0.45 + 0.35 * r.unit())), bh = int32_t(lh * (0.45 + 0.35 * r.unit()));
          double roll = r.unit();
          if (bw < 300 || bh < 300) continue;
          int32_t lx0 = px0 + li * lw, ly0 = py0 + lj * lh;
          int32_t bx0 = lx0 + 50 + int32_t((lw - bw - 100) * r.unit());
          int32_t by0 = ly0 + 50 + int32_t((lh - bh - 100) * r.unit());
          int32_t bx1 = bx0 + bw, by1 = by0 + bh;
          Feature f;
          f.id = make_id(ci, kCodeBuilding, bseq++);
          f.kind = Kind::Building;
          if (roll < 0.7) {
            f.parts.push_back({{bx0, by0}, {bx1, by0}, {bx1, by1}, {bx0, by1}});
          } else if (roll < 0.9) {
            int32_t cw = int32_t(bw * (0.3 + 0.3 * r.unit())), ch = int32_t(bh * (0.3 + 0.3 * r.unit()));
            switch (r.below(4)) {
              case 0: f.parts.push_back({{bx0, by0}, {bx1 - cw, by0}, {bx1 - cw, by0 + ch}, {bx1, by0 + ch}, {bx1, by1}, {bx0, by1}}); break;
              case 1: f.parts.push_back({{bx0 + cw, by0}, {bx1, by0}, {bx1, by1}, {bx0, by1}, {bx0, by0 + ch}, {bx0 + cw, by0 + ch}}); break;
              case 2: f.parts.push_back({{bx0, by0}, {bx1, by0}, {bx1, by1 - ch}, {bx1 - cw, by1 - ch}, {bx1 - cw, by1}, {bx0, by1}}); break;
              default: f.parts.push_back({{bx0, by0}, {bx1, by0}, {bx1, by1}, {bx0 + cw, by1}, {bx0 + cw, by1 - ch}, {bx0, by1 - ch}}); break;
            }
          } else {
            // Rotation by a rational angle (no trigonometry, so results are
            // identical on every platform): cos = (1-t^2)/(1+t^2), sin = 2t/(1+t^2).
            double t = (r.unit() - 0.5) * 0.36;
            double c = (1 - t * t) / (1 + t * t), s = 2 * t / (1 + t * t);
            double mx = (bx0 + bx1) / 2.0, my = (by0 + by1) / 2.0, hw = bw * 0.375, hh = bh * 0.375;
            const double dx[4] = {-hw, hw, hw, -hw}, dy[4] = {-hh, -hh, hh, hh};
            std::vector<Point> ring;
            for (int k = 0; k < 4; ++k)
              ring.push_back({int32_t(mx + dx[k] * c - dy[k] * s + 0.5), int32_t(my + dx[k] * s + dy[k] * c + 0.5)});
            f.parts.push_back(std::move(ring));
          }
          out.push_back(std::move(f));
        }
      }
    }
  }
}

void World::labels(int cx, int cy, std::vector<Feature>& out) const {
  const int32_t x0 = cx * kCell, y0 = cy * kCell;
  const uint64_t ci = cell_index(cx, cy);
  const int n = lines(cx, cy);
  uint64_t seq = 0;
  auto add = [&](Point at, uint8_t klass, uint32_t prio, std::string name) {
    Feature f;
    f.id = make_id(ci, kCodeLabel, seq++);
    f.kind = Kind::Label;
    f.klass = klass;
    f.width = prio;
    f.name = std::move(name);
    f.parts.push_back({at});
    out.push_back(std::move(f));
  };
  int32_t firstY = n > 0 ? line_pos(cx, cy, false, 0) : y0 + kCell;
  int32_t firstX = n > 0 ? line_pos(cx, cy, true, 0) : x0 + kCell;
  for (int vertical = 1; vertical >= 0; --vertical) {
    for (int i = 0; i < n; ++i) {
      uint64_t h = hash(seed_, 0x4C, ci, vertical, i);
      if (unit_of(h) >= 0.35) continue;
      int32_t p = line_pos(cx, cy, vertical != 0, i);
      Point at = vertical ? Point{p, (y0 + firstY) / 2} : Point{(x0 + firstX) / 2, p};
      add(at, kStreetLabel, 100 + uint32_t(h % 400), street_name(hash(seed_, 0x4E, ci, vertical, i)));
    }
  }
  uint64_t h = hash(seed_, 0x50, ci);
  if (unit_of(h) < 0.02 + 0.3 * urban(cx, cy)) {
    Point at{x0 + 2000 + int32_t(hash(h, 1) % (kCell - 4000)), y0 + 2000 + int32_t(hash(h, 2) % (kCell - 4000))};
    add(at, kPlaceLabel, 600 + uint32_t(h % 400), place_name(hash(seed_, 0x4F, ci)));
  }
}

void World::cell(int cx, int cy, uint32_t mask, std::vector<Feature>& out) const {
  if (cx < 0 || cy < 0 || cx >= kGrid || cy >= kGrid) return;
  if (mask & kMaskArterial) arterials(cx, cy, out);
  if (mask & kMaskLocal) locals(cx, cy, out);
  if (mask & (kMaskParcel | kMaskBuilding)) blocks(cx, cy, mask, out);
  if (mask & kMaskRiver)
    for (int r = 0; r < kRivers; ++r)
      if (river_owner_row(r, cx) == cy) river_piece(r, cx, out);
  if (mask & kMaskLabel) labels(cx, cy, out);
}

}  // namespace tc
