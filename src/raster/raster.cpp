#include "raster/raster.h"

#include <algorithm>
#include <cmath>

#include "gen/world.h"

namespace tc {

const Rgb kBackground{242, 239, 233};

View tile_view(int z, int x, int y) {
  double t = double(int64_t(1) << (kWorldLog2 - z));
  return View{x * t, y * t, t / kTilePx, kTilePx, kTilePx};
}

uint32_t visible_mask(int z) {
  uint32_t m = kMaskRiver;
  if (z >= 7) m |= kMaskArterial;
  if (z >= 12) m |= kMaskLocal;
  if (z >= 14) m |= kMaskParcel | kMaskBuilding;
  if (z >= 10) m |= kMaskLabel;
  return m;
}

bool visible_at(const Feature& f, int z) {
  uint32_t m = visible_mask(z);
  switch (f.kind) {
    case Kind::Parcel: return m & kMaskParcel;
    case Kind::River: return m & kMaskRiver;
    case Kind::Building: return m & kMaskBuilding;
    case Kind::Road: return m & (f.klass == kArterial ? kMaskArterial : kMaskLocal);
    case Kind::Label: return (f.klass == kPlaceLabel && z >= 10) || (f.klass == kStreetLabel && z >= 15);
  }
  return false;
}

Rgb fill_of(const Feature& f) {
  switch (f.kind) {
    case Kind::Parcel: return {226, 221, 211};
    case Kind::River: return {160, 200, 228};
    case Kind::Building: return {196, 182, 170};
    case Kind::Road: return f.klass == kArterial ? Rgb{247, 214, 120} : Rgb{255, 255, 255};
    case Kind::Label: return {40, 40, 40};
  }
  return {0, 0, 0};
}

double min_stroke_px(const Feature& f) {
  if (f.kind == Kind::Road && f.klass == kArterial) return 1.5;
  return 1.0;
}

namespace {

struct Seg {
  double ax, ay, bx, by, dx, dy, len2;
};

void blend(Image& img, int x, int y, Rgb c, int k) {
  size_t i = (size_t(y) * img.w + x) * 3;
  img.px[i] = uint8_t((img.px[i] * (16 - k) + c.r * k + 8) / 16);
  img.px[i + 1] = uint8_t((img.px[i + 1] * (16 - k) + c.g * k + 8) / 16);
  img.px[i + 2] = uint8_t((img.px[i + 2] * (16 - k) + c.b * k + 8) / 16);
}

bool inside_polygon(const std::vector<std::vector<Point>>& rings, double px, double py) {
  bool in = false;
  for (const auto& r : rings) {
    for (size_t i = 0, n = r.size(), j = n - 1; i < n; j = i++) {
      double xi = r[i].x, yi = r[i].y, xj = r[j].x, yj = r[j].y;
      if ((yi > py) != (yj > py)) {
        double xc = xj + (py - yj) * (xi - xj) / (yi - yj);
        if (px < xc) in = !in;
      }
    }
  }
  return in;
}

template <class InsideFn>
void cover(Image& img, const View& v, double x0, double y0, double x1, double y1, Rgb c, InsideFn inside) {
  int i0 = std::max(0, int(std::floor((x0 - v.ox) / v.upp)));
  int j0 = std::max(0, int(std::floor((y0 - v.oy) / v.upp)));
  int i1 = std::min(v.w - 1, int(std::floor((x1 - v.ox) / v.upp)));
  int j1 = std::min(v.h - 1, int(std::floor((y1 - v.oy) / v.upp)));
  for (int j = j0; j <= j1; ++j) {
    for (int i = i0; i <= i1; ++i) {
      int k = 0;
      for (int sy = 0; sy < 4; ++sy) {
        double py = v.oy + (j + (sy + 0.5) / 4.0) * v.upp;
        for (int sx = 0; sx < 4; ++sx) {
          double px = v.ox + (i + (sx + 0.5) / 4.0) * v.upp;
          if (inside(px, py)) ++k;
        }
      }
      if (k) blend(img, i, j, c, k);
    }
  }
}

void draw_polygon(Image& img, const View& v, const Feature& f) {
  BBox b = bbox_of(f);
  cover(img, v, double(b.x0), double(b.y0), double(b.x1), double(b.y1), fill_of(f),
        [&](double px, double py) { return inside_polygon(f.parts, px, py); });
}

void draw_line(Image& img, const View& v, const Feature& f) {
  double w = std::max(min_stroke_px(f), double(f.width) / v.upp) * v.upp;
  double hw = w / 2.0, hw2 = hw * hw;
  for (const auto& part : f.parts) {
    std::vector<Seg> segs;
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (size_t k = 0; k + 1 < part.size(); ++k) {
      Seg s{double(part[k].x), double(part[k].y), double(part[k + 1].x), double(part[k + 1].y), 0, 0, 0};
      s.dx = s.bx - s.ax;
      s.dy = s.by - s.ay;
      s.len2 = s.dx * s.dx + s.dy * s.dy;
      segs.push_back(s);
    }
    for (const Point& p : part) {
      x0 = std::min(x0, double(p.x)); y0 = std::min(y0, double(p.y));
      x1 = std::max(x1, double(p.x)); y1 = std::max(y1, double(p.y));
    }
    // Butt caps at the two ends, round joins at interior vertices.
    auto inside = [&](double px, double py) {
      for (size_t k = 0; k < segs.size(); ++k) {
        const Seg& s = segs[k];
        double ex = px - s.ax, ey = py - s.ay;
        if (s.len2 > 0) {
          double t = (ex * s.dx + ey * s.dy) / s.len2;
          if (t >= 0 && t <= 1) {
            double cx = ex - t * s.dx, cy = ey - t * s.dy;
            if (cx * cx + cy * cy <= hw2) return true;
          }
        }
        if (k > 0 && ex * ex + ey * ey <= hw2) return true;
      }
      return false;
    };
    cover(img, v, x0 - hw, y0 - hw, x1 + hw, y1 + hw, fill_of(f), inside);
  }
}

}  // namespace

Image render(std::vector<const Feature*> fs, const View& v, int zoom) {
  Image img;
  img.w = v.w;
  img.h = v.h;
  img.px.resize(size_t(v.w) * v.h * 3);
  for (size_t i = 0; i < img.px.size(); i += 3) {
    img.px[i] = kBackground.r; img.px[i + 1] = kBackground.g; img.px[i + 2] = kBackground.b;
  }
  fs.erase(std::remove_if(fs.begin(), fs.end(),
                          [&](const Feature* f) { return f->kind == Kind::Label || (zoom >= 0 && !visible_at(*f, zoom)); }),
           fs.end());
  std::sort(fs.begin(), fs.end(), [](const Feature* a, const Feature* b) {
    int ra = paint_rank(*a), rb = paint_rank(*b);
    return ra != rb ? ra < rb : a->id < b->id;
  });
  for (const Feature* f : fs) {
    if (is_polygon(f->kind)) draw_polygon(img, v, *f);
    else draw_line(img, v, *f);
  }
  return img;
}

Image render(const std::vector<Feature>& fs, const View& v, int zoom) {
  std::vector<const Feature*> ptrs;
  ptrs.reserve(fs.size());
  for (const auto& f : fs) ptrs.push_back(&f);
  return render(std::move(ptrs), v, zoom);
}

}  // namespace tc
