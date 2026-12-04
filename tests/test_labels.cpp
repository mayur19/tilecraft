#include "check.h"
#include "check/labels.h"

using namespace tc;

namespace {
Feature label(uint64_t id, int prio, Point at, const char* name, uint8_t klass = kStreetLabel) {
  Feature f;
  f.id = id;
  f.kind = Kind::Label;
  f.klass = klass;
  f.width = uint32_t(prio);
  f.name = name;
  f.parts = {{at}};
  return f;
}
}  // namespace

TEST(labels_box_size_follows_spec) {
  // "Abc Street": 10 characters at 12 px: (10*12*6+9)/10 + 4 = 76 px wide,
  // 12*12/10 + 2 = 16 px tall; 16 tile units per pixel; z15 tile units = world units.
  LabelBox b = label_box(label(1, 200, {100000, 50000}, "Abc Street"), 15);
  CHECK_EQ(b.x0, int64_t(100000 - 608));
  CHECK_EQ(b.x1, int64_t(100000 + 608));
  CHECK_EQ(b.y0, int64_t(50000 - 128));
  CHECK_EQ(b.y1, int64_t(50000 + 128));
  LabelBox p = label_box(label(2, 900, {100000, 50000}, "Kalo", kPlaceLabel), 15);
  CHECK_EQ(p.x1 - p.x0, int64_t(((4 * 16 * 6 + 9) / 10 + 4) * 16));  // 42 px
  CHECK_EQ(p.y1 - p.y0, int64_t((16 * 12 / 10 + 2) * 16));            // 21 px
}

TEST(labels_reference_is_greedy_by_priority) {
  std::vector<Feature> ls{label(1, 300, {200000, 50000}, "Far Street"), label(2, 400, {100300, 50000}, "Clash Lane"),
                          label(3, 500, {100000, 50000}, "Top Road")};
  auto kept = place_labels_reference(ls, 15);
  CHECK_EQ(kept.size(), size_t(2));
  CHECK_EQ(kept[0].id, uint64_t(3));
  CHECK_EQ(kept[1].id, uint64_t(1));
}

TEST(labels_checker_finds_overlaps_and_edge_disagreements) {
  Tile a, b;
  a.z = b.z = 15;
  a.x = 10; b.x = 11; a.y = b.y = 20;
  // Label 7 straddles the edge between tiles a and b.
  a.labels.push_back({7, 300, {4000, 100}, 3900, 50, 4200, 150});
  b.labels.push_back({7, 300, {-96, 100}, -196, 50, 104, 150});
  CHECK(check_labels({a, b}).pass);
  b.labels[0].x1 = 110;
  LabelReport r = check_labels({a, b});
  CHECK_EQ(r.inconsistent, int64_t(1));
  Tile c = a;
  c.labels.push_back({8, 200, {4100, 120}, 4000, 60, 4300, 170});
  LabelReport r2 = check_labels({c});
  CHECK_EQ(r2.overlaps, int64_t(1));
  CHECK(!r2.pass);
}
