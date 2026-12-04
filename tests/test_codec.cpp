#include <algorithm>

#include "check.h"
#include "feature/codec.h"
#include "gen/world.h"

using namespace tc;

namespace {
std::vector<Feature> small() {
  Feature a;
  a.id = 1; a.kind = Kind::Building;
  a.parts = {{{10, 10}, {40, 10}, {40, 30}, {10, 30}}};
  Feature b;
  b.id = 2; b.kind = Kind::Road; b.klass = kLocal; b.width = 800; b.node_a = 7; b.node_b = 9;
  b.parts = {{{0, 0}, {100, 5}, {200, 0}}};
  Feature c;
  c.id = 3; c.kind = Kind::Label; c.klass = kPlaceLabel; c.width = 700; c.name = "Torven";
  c.parts = {{{55, 66}}};
  return {a, b, c};
}
}  // namespace

TEST(codec_round_trips_generated_cells) {
  World w;
  Profile p = profile_by_name("dev");
  for (int k = 0; k < 16; ++k) {
    std::vector<Feature> fs;
    w.cell(p.win.cx0 + k * 3, p.win.cy0 + k * 2, kMaskAll, fs);
    CHECK(!fs.empty());
    CHECK(decode_block(encode_block(fs)) == fs);
  }
}

TEST(codec_rejects_every_single_bit_flip) {
  std::string b = encode_block(small());
  int accepted = 0;
  for (size_t i = 0; i < b.size(); ++i)
    for (int bit = 0; bit < 8; ++bit) {
      std::string m = b;
      m[i] = char(m[i] ^ (1 << bit));
      try { decode_block(m); ++accepted; } catch (const DecodeError&) {}
    }
  CHECK_EQ(accepted, 0);
}

TEST(codec_rejects_every_truncation) {
  std::string b = encode_block(small());
  for (size_t n = 0; n < b.size(); ++n) CHECK_THROWS(decode_block(std::string_view(b.data(), n)));
}

TEST(codec_rejects_malformed_features) {
  auto bad = small();
  bad[0].parts[0] = {{0, 0}, {10, 0}};  // polygon with two points
  CHECK_THROWS(decode_block(encode_block(bad)));
  bad = small();
  std::reverse(bad[0].parts[0].begin(), bad[0].parts[0].end());  // negative outer ring
  CHECK_THROWS(decode_block(encode_block(bad)));
  bad = small();
  bad[1].width = 0;
  CHECK_THROWS(decode_block(encode_block(bad)));
  bad = small();
  bad[2].parts[0].push_back({1, 1});
  CHECK_THROWS(decode_block(encode_block(bad)));
}
