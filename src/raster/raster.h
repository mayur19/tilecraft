// The reference rasteriser (docs/SPEC.md section 6). Deliberately slow and
// simple: 4x4 point samples per pixel, exact inside tests, integer blending.
// It defines what a correct tile looks like; the engine is compared to it.
#pragma once
#include <cstdint>
#include <vector>

#include "engine/tile.h"
#include "feature/feature.h"

namespace tc {

constexpr int kTilePx = 256;
constexpr int kMaxZoom = 16;

struct Rgb {
  uint8_t r, g, b;
};

struct Image {
  int w = 0, h = 0;
  std::vector<uint8_t> px;  // RGB, row major
  Rgb at(int x, int y) const { size_t i = (size_t(y) * w + x) * 3; return {px[i], px[i + 1], px[i + 2]}; }
};

// Maps pixels to source units: pixel (i, j) covers [ox + i*upp, ox + (i+1)*upp).
struct View {
  double ox = 0, oy = 0, upp = 1;
  int w = kTilePx, h = kTilePx;
};

View tile_view(int z, int x, int y);

// Zoom visibility rules (SPEC 6.2).
bool visible_at(const Feature& f, int z);
uint32_t visible_mask(int z);

Rgb fill_of(const Feature& f);
double min_stroke_px(const Feature& f);
extern const Rgb kBackground;

// Renders features in painter order. Labels are never drawn.
// zoom < 0 draws every feature regardless of the visibility rules.
Image render(std::vector<const Feature*> features, const View& v, int zoom);
Image render(const std::vector<Feature>& features, const View& v, int zoom);

}  // namespace tc
