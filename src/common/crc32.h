#pragma once
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace tc {

uint32_t crc32(const void* data, size_t n, uint32_t crc = 0);
inline uint32_t crc32(std::string_view s) { return crc32(s.data(), s.size()); }

// 64-bit FNV-1a, used for corpus digests.
inline uint64_t fnv1a(std::string_view s, uint64_t h = 0xcbf29ce484222325ull) {
  for (unsigned char c : s) { h ^= c; h *= 0x100000001b3ull; }
  return h;
}

}  // namespace tc
