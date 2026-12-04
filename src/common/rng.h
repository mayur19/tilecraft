// Deterministic hashing and random numbers. Everything the generator draws
// comes from here, so a cell can be rebuilt on its own from (seed, cell).
#pragma once
#include <cstdint>

namespace tc {

inline uint64_t mix64(uint64_t z) {
  z += 0x9E3779B97F4A7C15ull;
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
  return z ^ (z >> 31);
}

inline uint64_t hash(uint64_t a) { return mix64(a); }
inline uint64_t hash(uint64_t a, uint64_t b) { return mix64(a ^ mix64(b + 0x632BE59BD9B4E019ull)); }
template <class... Rest>
inline uint64_t hash(uint64_t a, uint64_t b, Rest... rest) {
  return hash(hash(a, b), static_cast<uint64_t>(rest)...);
}

// A value in [0, 1) taken from the top 53 bits of a hash.
inline double unit_of(uint64_t h) { return double(h >> 11) * (1.0 / 9007199254740992.0); }

class Rng {
 public:
  explicit Rng(uint64_t seed) : s_(seed) {}
  uint64_t next() { return mix64(s_++); }
  double unit() { return unit_of(next()); }
  uint32_t below(uint32_t n) { return uint32_t(((next() >> 32) * uint64_t(n)) >> 32); }
  int32_t range(int32_t lo, int32_t hi) { return lo + int32_t(below(uint32_t(hi - lo + 1))); }
  bool chance(double p) { return unit() < p; }

 private:
  uint64_t s_;
};

}  // namespace tc
