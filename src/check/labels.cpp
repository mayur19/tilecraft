#include "check/labels.h"

#include <algorithm>
#include <map>
#include <unordered_map>

#include "gen/world.h"

namespace tc {

LabelBox label_box(const Feature& f, int z) {
  const Point& p = f.parts[0][0];
  int64_t gx = to_tile_units(p.x, 0, z), gy = to_tile_units(p.y, 0, z);
  int em = f.klass == kPlaceLabel ? 16 : 12;
  int64_t w_px = (int64_t(f.name.size()) * em * 6 + 9) / 10 + 4;
  int64_t h_px = int64_t(em) * 12 / 10 + 2;
  const int64_t u = kTileExtent / 256;  // tile units per pixel
  LabelBox b;
  b.id = f.id;
  b.priority = int(f.width);
  b.x0 = gx - w_px * u / 2;
  b.x1 = b.x0 + w_px * u;
  b.y0 = gy - h_px * u / 2;
  b.y1 = b.y0 + h_px * u;
  return b;
}

bool boxes_overlap(const LabelBox& a, const LabelBox& b) {
  return a.x0 < b.x1 && b.x0 < a.x1 && a.y0 < b.y1 && b.y0 < a.y1;
}

namespace {
// Coarse grid so overlap checks stay near linear.
class Grid {
 public:
  explicit Grid(int64_t cell) : cell_(cell) {}
  template <class Fn>
  void each(const LabelBox& b, Fn fn) const {
    for (int64_t gy = fdiv(b.y0); gy <= fdiv(b.y1 - 1); ++gy)
      for (int64_t gx = fdiv(b.x0); gx <= fdiv(b.x1 - 1); ++gx) {
        auto it = cells_.find(key(gx, gy));
        if (it != cells_.end()) for (size_t i : it->second) fn(i);
      }
  }
  void add(const LabelBox& b, size_t idx) {
    for (int64_t gy = fdiv(b.y0); gy <= fdiv(b.y1 - 1); ++gy)
      for (int64_t gx = fdiv(b.x0); gx <= fdiv(b.x1 - 1); ++gx) cells_[key(gx, gy)].push_back(idx);
  }

 private:
  int64_t cell_;
  std::unordered_map<uint64_t, std::vector<size_t>> cells_;
  int64_t fdiv(int64_t v) const { return v >= 0 ? v / cell_ : -((-v + cell_ - 1) / cell_); }
  static uint64_t key(int64_t x, int64_t y) { return (uint64_t(x) << 32) ^ uint64_t(uint32_t(y)); }
};
}  // namespace

std::vector<LabelBox> place_labels_reference(const std::vector<Feature>& labels, int z) {
  std::vector<LabelBox> cand;
  for (const Feature& f : labels) if (f.kind == Kind::Label) cand.push_back(label_box(f, z));
  std::sort(cand.begin(), cand.end(), [](const LabelBox& a, const LabelBox& b) {
    return a.priority != b.priority ? a.priority > b.priority : a.id < b.id;
  });
  std::vector<LabelBox> kept;
  Grid grid(kTileExtent);
  for (const LabelBox& b : cand) {
    bool clash = false;
    grid.each(b, [&](size_t i) { if (!clash && boxes_overlap(kept[i], b)) clash = true; });
    if (clash) continue;
    grid.add(b, kept.size());
    kept.push_back(b);
  }
  return kept;
}

LabelReport check_labels(const std::vector<Tile>& tiles) {
  LabelReport r;
  std::map<uint64_t, LabelBox> placed;
  for (const Tile& t : tiles) {
    for (const PlacedLabel& l : t.labels) {
      LabelBox b{l.id, l.priority, int64_t(t.x) * kTileExtent + l.x0, int64_t(t.y) * kTileExtent + l.y0,
                 int64_t(t.x) * kTileExtent + l.x1, int64_t(t.y) * kTileExtent + l.y1};
      auto [it, fresh] = placed.emplace(l.id, b);
      if (!fresh && (it->second.x0 != b.x0 || it->second.y0 != b.y0 || it->second.x1 != b.x1 || it->second.y1 != b.y1))
        r.inconsistent++;
    }
  }
  std::vector<LabelBox> all;
  for (auto& [id, b] : placed) all.push_back(b);
  Grid grid(kTileExtent);
  for (size_t i = 0; i < all.size(); ++i) {
    std::vector<size_t> hits;
    grid.each(all[i], [&](size_t j) { if (boxes_overlap(all[i], all[j])) hits.push_back(j); });
    std::sort(hits.begin(), hits.end());
    r.overlaps += int64_t(std::unique(hits.begin(), hits.end()) - hits.begin());
    grid.add(all[i], i);
  }
  r.placed = int64_t(all.size());
  r.pass = r.overlaps == 0 && r.inconsistent == 0;
  return r;
}

}  // namespace tc
