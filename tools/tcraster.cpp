// tcraster: render one reference tile to PNG.
//
//   tcraster --profile dev --z 14 --x X --y Y --out tile.png
//   tcraster --profile dev --z 14 --centre --out tile.png   (tile at the window centre)
#include <chrono>
#include <cstdio>
#include <fstream>

#include "args.h"
#include "common/png.h"
#include "engine/gather.h"
#include "raster/raster.h"

using namespace tc;

int main(int argc, char** argv) {
  try {
    Args a(argc, argv);
    Profile p = profile_by_name(a.get("profile", "dev"));
    int z = int(a.num("z", 14));
    if (z < 0 || z > kMaxZoom) throw std::invalid_argument("zoom must be 0..16");
    int64_t x = a.num("x", -1), y = a.num("y", -1);
    if (x < 0 || y < 0 || a.get("centre", "") == "") {
      int64_t side = int64_t(1) << (kWorldLog2 - z);
      int64_t mid = (int64_t(p.win.cx0) + p.win.cells / 2) * kCell;
      int64_t midy = (int64_t(p.win.cy0) + p.win.cells / 2) * kCell;
      if (x < 0) x = mid / side;
      if (y < 0) y = midy / side;
    }
    World w;
    auto t0 = std::chrono::steady_clock::now();
    auto src = gather_tile_source(w, p.win, z, int(x), int(y));
    Image img = render(src, tile_view(z, int(x), int(y)), z);
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::string out = a.get("out", "tile.png");
    std::ofstream(out, std::ios::binary) << encode_png_rgb(img.w, img.h, img.px);
    std::printf("z%d/%lld/%lld: %zu source features, %.1f ms -> %s\n", z, (long long)x, (long long)y, src.size(), ms, out.c_str());
    return 0;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "tcraster: %s\n", e.what());
    return 1;
  }
}
