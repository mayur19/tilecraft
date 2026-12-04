#include "engine/baseline.h"

#include <cmath>

#include "gen/world.h"

namespace tc {

Tile baseline_tile(const std::vector<Feature>& source, int z, int x, int y) {
  Tile t;
  t.z = z; t.x = x; t.y = y;
  int64_t side = int64_t(1) << (kWorldLog2 - z);
  int64_t ox = x * side, oy = y * side;
  double scale = double(kTileExtent) / double(side);
  for (const Feature& f : source) {
    if (f.kind == Kind::Label || !visible_at(f, z)) continue;
    TileFeature tf;
    tf.id = f.id;
    tf.kind = f.kind;
    tf.klass = f.klass;
    tf.width = f.width * scale;
    for (const auto& part : f.parts) {
      std::vector<Point> q;
      for (const Point& p : part) {
        Point tp{int32_t(to_tile_units(p.x, ox, z)), int32_t(to_tile_units(p.y, oy, z))};
        if (q.empty() || !(q.back() == tp)) q.push_back(tp);
      }
      if (is_polygon(f.kind) && q.size() > 1 && q.front() == q.back()) q.pop_back();
      tf.parts.push_back(std::move(q));
    }
    t.features.push_back(std::move(tf));
  }
  return t;
}

Image render_tile_features(const Tile& t) {
  // Draw in 1/16 tile units so fractional widths survive the integer model.
  std::vector<Feature> fs;
  fs.reserve(t.features.size());
  for (const TileFeature& tf : t.features) {
    Feature f;
    f.id = tf.id;
    f.kind = tf.kind;
    f.klass = tf.klass;
    f.width = uint32_t(std::max(1.0, std::floor(tf.width * 16.0 + 0.5)));
    for (const auto& part : tf.parts) {
      std::vector<Point> q;
      for (const Point& p : part) q.push_back({p.x * 16, p.y * 16});
      f.parts.push_back(std::move(q));
    }
    fs.push_back(std::move(f));
  }
  View v{0, 0, 16.0 * kTileExtent / kTilePx, kTilePx, kTilePx};
  return render(fs, v, -1);
}

}  // namespace tc
