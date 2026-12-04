// Binary feature blocks (docs/SPEC.md section 3): a checksummed list of
// features with zigzag delta coordinates. The decoder is strict: any flipped
// bit, truncation or out-of-range field is an error, never a guess.
#pragma once
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "feature/feature.h"

namespace tc {

struct DecodeError : std::runtime_error {
  using std::runtime_error::runtime_error;
};

std::string encode_block(const std::vector<Feature>& features);
std::vector<Feature> decode_block(std::string_view bytes);

// Checks the per-kind geometry rules from SPEC section 2.3.
// Returns an empty string when the feature is well formed.
std::string validate_feature(const Feature& f);

}  // namespace tc
