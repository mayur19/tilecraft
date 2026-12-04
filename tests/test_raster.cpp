// Hand-worked reference rasters. Each expected value was worked out on paper
// from the sampling rule in SPEC 6.3 (4x4 samples at (i + (s + 0.5) / 4)).
#include "check.h"
#include "raster/compare.h"
#include "raster/raster.h"

using namespace tc;

namespace {
Feature rect(uint64_t id, int x0, int y0, int x1, int y1) {
  Feature f;
  f.id = id;
  f.kind = Kind::Building;
  f.parts = {{{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}};
  return f;
}
Feature line(uint64_t id, uint8_t klass, uint32_t width, Point a, Point b) {
  Feature f;
  f.id = id;
  f.kind = Kind::Road;
  f.klass = klass;
  f.width = width;
  f.parts = {{a, b}};
  return f;
}
uint8_t mix(uint8_t under, uint8_t over, int k) { return uint8_t((under * (16 - k) + over * k + 8) / 16); }
Rgb mix(Rgb u, Rgb o, int k) { return {mix(u.r, o.r, k), mix(u.g, o.g, k), mix(u.b, o.b, k)}; }
bool same(Rgb a, Rgb b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

// Checks every pixel of an 8x8 image against a grid of coverage counts.
void expect(const Image& img, const char* const rows[8], Rgb under, Rgb over) {
  for (int y = 0; y < 8; ++y)
    for (int x = 0; x < 8; ++x) {
      char c = rows[y][x];
      int k = c == '.' ? 0 : (c == '#' ? 16 : (c == 'h' ? 8 : 12));  // '3' = three quarters
      if (!same(img.at(x, y), mix(under, over, k))) {
        CHECK(false);
        std::printf("    pixel (%d,%d) expected coverage %d/16\n", x, y, k);
        return;
      }
    }
}
const View k8{0, 0, 2.0, 8, 8};  // 2 world units per pixel
}  // namespace

TEST(raster_axis_aligned_rectangle) {
  // x 5..10 world = 2.5..5 px, y 2..6 world = 1..3 px.
  Image img = render({rect(1, 5, 2, 10, 6)}, k8, -1);
  const char* rows[8] = {"........", "..h##...", "..h##...", "........",
                         "........", "........", "........", "........"};
  Feature probe = rect(0, 0, 0, 1, 1);
  expect(img, rows, kBackground, fill_of(probe));
}

TEST(raster_thin_line_gets_half_coverage_on_two_rows) {
  // Local road, width 2 world units = 1 px, along y = 8 world (4 px), x 2..12 world (1..6 px).
  Feature road = line(2, kLocal, 2, {2, 8}, {12, 8});
  Image img = render({road}, k8, -1);
  const char* rows[8] = {"........", "........", "........", ".hhhhh..",
                         ".hhhhh..", "........", "........", "........"};
  expect(img, rows, kBackground, fill_of(road));
}

TEST(raster_minimum_stroke_widens_arterials) {
  // Width 1 world unit is 0.5 px, below the 1.5 px minimum for arterials:
  // half width 1.5 world units covers three of the four sample rows.
  Feature road = line(3, kArterial, 1, {2, 8}, {12, 8});
  Image img = render({road}, k8, -1);
  const char* rows[8] = {"........", "........", "........", ".33333..",
                         ".33333..", "........", "........", "........"};
  expect(img, rows, kBackground, fill_of(road));
}

TEST(raster_paints_in_kind_order_not_input_order) {
  Feature road = line(4, kLocal, 2, {2, 8}, {12, 8});
  Feature building = rect(5, 0, 0, 16, 16);
  Image img = render({road, building}, k8, -1);
  const char* rows[8] = {"........", "........", "........", ".hhhhh..",
                         ".hhhhh..", "........", "........", "........"};
  expect(img, rows, fill_of(building), fill_of(road));
}

TEST(raster_respects_zoom_rules_and_skips_labels) {
  Feature building = rect(6, 0, 0, 16, 16);
  Feature label;
  label.id = 7; label.kind = Kind::Label; label.name = "Ka"; label.width = 900; label.klass = kPlaceLabel;
  label.parts = {{{4, 4}}};
  Image hidden = render({building, label}, k8, 13);
  for (int y = 0; y < 8; ++y)
    for (int x = 0; x < 8; ++x) CHECK(same(hidden.at(x, y), kBackground));
  Image shown = render({building}, k8, 14);
  CHECK(same(shown.at(3, 3), fill_of(building)));
}

TEST(compare_tolerance_rules) {
  Image a = render(std::vector<Feature>{}, View{0, 0, 1, 256, 256}, -1);
  Image b = a;
  CHECK(compare(a, b).pass);
  b.px[0] = uint8_t(b.px[0] - 100);  // one strong pixel: allowed
  CHECK(compare(a, b).pass);
  Image c = a;
  for (int y = 10; y < 15; ++y)
    for (int x = 10; x < 15; ++x) c.px[(size_t(y) * 256 + x) * 3] = 0;  // 25 strong pixels together
  CompareResult rc = compare(a, c);
  CHECK(!rc.pass);
  CHECK_EQ(rc.largest_strong_cluster, 25);
  Image d = a;
  for (int i = 0; i < 300; ++i) d.px[size_t(i * 7919 % 65536) * 3] = uint8_t(a.px[0] - 20);  // weak but many
  CompareResult rd = compare(a, d);
  CHECK(rd.mismatched > 131);
  CHECK(!rd.pass);
}
