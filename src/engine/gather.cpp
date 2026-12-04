#include "engine/gather.h"

#include <algorithm>

#include "engine/tile.h"
#include "raster/raster.h"

namespace tc {

namespace {
struct CellRange {
  int64_t cx0, cy0, cx1, cy1;
};

CellRange cells_for(const Window& win, int z, int64_t tx0, int64_t ty0, int64_t tx1, int64_t ty1) {
  int64_t side = int64_t(1) << (kWorldLog2 - z);
  CellRange r{tx0 * side / kCell - 1, ty0 * side / kCell - 1, ((tx1 + 1) * side - 1) / kCell + 1,
              ((ty1 + 1) * side - 1) / kCell + 1};
  r.cx0 = std::max<int64_t>(r.cx0, win.cx0);
  r.cy0 = std::max<int64_t>(r.cy0, win.cy0);
  r.cx1 = std::min<int64_t>(r.cx1, win.cx0 + win.cells - 1);
  r.cy1 = std::min<int64_t>(r.cy1, win.cy0 + win.cells - 1);
  return r;
}
}  // namespace

std::vector<Feature> gather_tile_source(const World& world, const Window& win, int z, int x, int y) {
  int64_t side = int64_t(1) << (kWorldLog2 - z);
  int64_t buf = side * kTileBuffer / kTileExtent;
  int64_t qx0 = x * side - buf, qy0 = y * side - buf, qx1 = (x + 1) * side + buf, qy1 = (y + 1) * side + buf;
  uint32_t mask = visible_mask(z) & ~uint32_t(kMaskLabel);
  CellRange r = cells_for(win, z, x, y, x, y);
  std::vector<Feature> all;
  if (mask & ~uint32_t(kMaskRiver))
    for (int64_t cy = r.cy0; cy <= r.cy1; ++cy)
      for (int64_t cx = r.cx0; cx <= r.cx1; ++cx) world.cell(int(cx), int(cy), mask & ~uint32_t(kMaskRiver), all);
  for (int64_t cx = r.cx0; cx <= r.cx1; ++cx)
    for (int rv = 0; rv < World::kRivers; ++rv)
      if (win.contains(cx, world.river_owner_row(rv, int(cx)))) world.river_piece(rv, int(cx), all);
  std::vector<Feature> out;
  for (auto& f : all) {
    BBox b = bbox_of(f);
    int64_t pad = f.width;
    if (b.x1 + pad < qx0 || b.y1 + pad < qy0 || b.x0 - pad > qx1 || b.y0 - pad > qy1) continue;
    out.push_back(std::move(f));
  }
  return out;
}

std::vector<Feature> gather_labels(const World& world, const Window& win, int z, int tx0, int ty0, int tx1, int ty1) {
  std::vector<Feature> all, out;
  if (!(visible_mask(z) & kMaskLabel)) return out;
  CellRange r = cells_for(win, z, tx0, ty0, tx1, ty1);
  for (int64_t cy = r.cy0; cy <= r.cy1; ++cy)
    for (int64_t cx = r.cx0; cx <= r.cx1; ++cx) world.cell(int(cx), int(cy), kMaskLabel, all);
  for (auto& f : all) if (visible_at(f, z)) out.push_back(std::move(f));
  return out;
}

}  // namespace tc
