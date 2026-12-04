// Invented names for labels. Built from syllables so they are never real.
#include <array>
#include <string>

#include "common/rng.h"
#include "gen/world.h"

namespace tc {

namespace {
constexpr std::array<const char*, 24> kSyl = {"ka", "lo", "ven", "dar", "mi", "tor", "sel", "bra",
                                              "un", "os", "fen", "ril", "gat", "mor", "pes", "lin",
                                              "dov", "har", "qua", "zel", "ar", "eth", "wy", "nor"};
constexpr std::array<const char*, 6> kSuffix = {" Street", " Lane", " Road", " Way", " Row", " Walk"};

std::string word(Rng& r, int syllables) {
  std::string w;
  for (int i = 0; i < syllables; ++i) w += kSyl[r.below(kSyl.size())];
  w[0] = char(w[0] - 'a' + 'A');
  return w;
}
}  // namespace

std::string street_name(uint64_t h) {
  Rng r(h);
  return word(r, 2 + int(r.below(2))) + kSuffix[r.below(kSuffix.size())];
}

std::string place_name(uint64_t h) {
  Rng r(h);
  return word(r, 2 + int(r.below(3)));
}

}  // namespace tc
