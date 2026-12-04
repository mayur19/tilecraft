// Raster comparison with the tolerance from docs/SPEC.md section 6.4.
#pragma once
#include <cstdint>

#include "raster/raster.h"

namespace tc {

struct CompareOptions {
  int channel_tolerance = 8;      // per channel, out of 255
  double min_match = 0.998;       // fraction of pixels within tolerance
  int strong_difference = 64;     // a channel difference this large is "strong"
  int max_strong_cluster = 4;     // largest allowed 8-connected group of strong pixels
};

struct CompareResult {
  int64_t pixels = 0;
  int64_t mismatched = 0;
  int largest_strong_cluster = 0;
  bool pass = false;
};

CompareResult compare(const Image& a, const Image& b, const CompareOptions& opt = {});

}  // namespace tc
