#include "raster/compare.h"

#include <algorithm>
#include <cstdlib>
#include <vector>

namespace tc {

CompareResult compare(const Image& a, const Image& b, const CompareOptions& opt) {
  CompareResult r;
  if (a.w != b.w || a.h != b.h) return r;
  r.pixels = int64_t(a.w) * a.h;
  std::vector<uint8_t> strong(size_t(r.pixels), 0);
  for (int64_t i = 0; i < r.pixels; ++i) {
    int d = 0;
    for (int c = 0; c < 3; ++c) d = std::max(d, std::abs(int(a.px[i * 3 + c]) - int(b.px[i * 3 + c])));
    if (d > opt.channel_tolerance) ++r.mismatched;
    if (d > opt.strong_difference) strong[size_t(i)] = 1;
  }
  std::vector<int64_t> stack;
  for (int64_t i = 0; i < r.pixels; ++i) {
    if (strong[size_t(i)] != 1) continue;
    int size = 0;
    stack.push_back(i);
    strong[size_t(i)] = 2;
    while (!stack.empty()) {
      int64_t p = stack.back();
      stack.pop_back();
      ++size;
      int x = int(p % a.w), y = int(p / a.w);
      for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx) {
          int nx = x + dx, ny = y + dy;
          if (nx < 0 || ny < 0 || nx >= a.w || ny >= a.h) continue;
          int64_t q = int64_t(ny) * a.w + nx;
          if (strong[size_t(q)] == 1) { strong[size_t(q)] = 2; stack.push_back(q); }
        }
    }
    r.largest_strong_cluster = std::max(r.largest_strong_cluster, size);
  }
  double matched = r.pixels ? double(r.pixels - r.mismatched) / double(r.pixels) : 0;
  r.pass = matched >= opt.min_match && r.largest_strong_cluster <= opt.max_strong_cluster;
  return r;
}

}  // namespace tc
