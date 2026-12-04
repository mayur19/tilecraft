#include "common/png.h"

#include "common/crc32.h"

namespace tc {

namespace {
void put_be32(std::string& s, uint32_t v) {
  s.push_back(char(v >> 24)); s.push_back(char(v >> 16)); s.push_back(char(v >> 8)); s.push_back(char(v));
}
void chunk(std::string& out, const char* type, const std::string& data) {
  put_be32(out, uint32_t(data.size()));
  std::string body(type, 4);
  body += data;
  out += body;
  put_be32(out, crc32(body));
}
}  // namespace

std::string encode_png_rgb(int w, int h, const std::vector<uint8_t>& rgb) {
  std::string raw;
  raw.reserve(size_t(h) * (size_t(w) * 3 + 1));
  for (int y = 0; y < h; ++y) {
    raw.push_back(0);
    raw.append(reinterpret_cast<const char*>(rgb.data()) + size_t(y) * w * 3, size_t(w) * 3);
  }
  std::string z;
  z.push_back(0x78); z.push_back(0x01);
  size_t pos = 0;
  do {
    size_t n = raw.size() - pos;
    if (n > 65535) n = 65535;
    bool last = pos + n == raw.size();
    z.push_back(last ? 1 : 0);
    z.push_back(char(n & 0xFF)); z.push_back(char(n >> 8));
    z.push_back(char(~n & 0xFF)); z.push_back(char((~n >> 8) & 0xFF));
    z.append(raw, pos, n);
    pos += n;
  } while (pos < raw.size());
  uint32_t a = 1, b = 0;
  for (unsigned char c : raw) { a = (a + c) % 65521; b = (b + a) % 65521; }
  put_be32(z, (b << 16) | a);

  std::string out("\x89PNG\r\n\x1a\n", 8);
  std::string ihdr;
  put_be32(ihdr, uint32_t(w)); put_be32(ihdr, uint32_t(h));
  ihdr.push_back(8); ihdr.push_back(2); ihdr.push_back(0); ihdr.push_back(0); ihdr.push_back(0);
  chunk(out, "IHDR", ihdr);
  chunk(out, "IDAT", z);
  chunk(out, "IEND", "");
  return out;
}

}  // namespace tc
