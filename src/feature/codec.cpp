#include "feature/codec.h"

#include <cstring>

#include "common/crc32.h"

namespace tc {

namespace {
constexpr char kMagic[4] = {'T', 'C', 'F', '1'};
constexpr uint64_t kMaxCount = 1u << 24;
constexpr uint64_t kMaxPoints = 1u << 20;
constexpr uint64_t kMaxName = 256;

void put_varint(std::string& s, uint64_t v) {
  while (v >= 0x80) { s.push_back(char((v & 0x7F) | 0x80)); v >>= 7; }
  s.push_back(char(v));
}
void put_zigzag(std::string& s, int64_t v) { put_varint(s, (uint64_t(v) << 1) ^ uint64_t(v >> 63)); }
void put_le32(std::string& s, uint32_t v) {
  for (int i = 0; i < 4; ++i) s.push_back(char((v >> (8 * i)) & 0xFF));
}
uint32_t get_le32(const unsigned char* p) {
  return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}

class Reader {
 public:
  Reader(const unsigned char* p, size_t n) : p_(p), n_(n) {}
  uint64_t varint() {
    uint64_t v = 0;
    for (int shift = 0; shift < 64; shift += 7) {
      if (i_ >= n_) throw DecodeError("feature block: truncated varint");
      unsigned char c = p_[i_++];
      if (shift == 63 && c > 1) throw DecodeError("feature block: varint overflow");
      v |= uint64_t(c & 0x7F) << shift;
      if (!(c & 0x80)) return v;
    }
    throw DecodeError("feature block: varint too long");
  }
  int64_t zigzag() { uint64_t v = varint(); return int64_t(v >> 1) ^ -int64_t(v & 1); }
  uint8_t byte() {
    if (i_ >= n_) throw DecodeError("feature block: truncated");
    return p_[i_++];
  }
  std::string bytes(size_t k) {
    if (n_ - i_ < k) throw DecodeError("feature block: truncated string");
    std::string s(reinterpret_cast<const char*>(p_ + i_), k);
    i_ += k;
    return s;
  }
  bool done() const { return i_ == n_; }

 private:
  const unsigned char* p_;
  size_t n_;
  size_t i_ = 0;
};
}  // namespace

std::string validate_feature(const Feature& f) {
  if (f.parts.empty()) return "no parts";
  switch (f.kind) {
    case Kind::Parcel:
    case Kind::Building:
      for (const auto& r : f.parts) {
        if (r.size() < 3) return "ring with fewer than 3 points";
        if (ring_area2(r) == 0) return "ring with zero area";
      }
      if (ring_area2(f.parts[0]) < 0) return "outer ring has negative orientation";
      break;
    case Kind::River:
    case Kind::Road:
      for (const auto& l : f.parts)
        if (l.size() < 2) return "line with fewer than 2 points";
      if (f.width == 0) return "line with zero width";
      break;
    case Kind::Label:
      if (f.parts.size() != 1 || f.parts[0].size() != 1) return "label must be exactly one point";
      if (f.name.empty()) return "label without text";
      break;
    default:
      return "unknown kind";
  }
  return "";
}

std::string encode_block(const std::vector<Feature>& fs) {
  std::string body;
  for (const Feature& f : fs) {
    put_varint(body, f.id);
    body.push_back(char(f.kind));
    body.push_back(char(f.klass));
    put_varint(body, f.width);
    put_varint(body, f.node_a);
    put_varint(body, f.node_b);
    put_varint(body, f.name.size());
    body += f.name;
    put_varint(body, f.parts.size());
    int64_t px = 0, py = 0;
    for (const auto& part : f.parts) {
      put_varint(body, part.size());
      for (const Point& p : part) {
        put_zigzag(body, int64_t(p.x) - px);
        put_zigzag(body, int64_t(p.y) - py);
        px = p.x;
        py = p.y;
      }
    }
  }
  std::string out(kMagic, 4);
  put_le32(out, uint32_t(fs.size()));
  put_le32(out, uint32_t(body.size()));
  out += body;
  put_le32(out, crc32(body));
  return out;
}

std::vector<Feature> decode_block(std::string_view bytes) {
  const auto* p = reinterpret_cast<const unsigned char*>(bytes.data());
  if (bytes.size() < 16) throw DecodeError("feature block: too short");
  if (std::memcmp(p, kMagic, 4) != 0) throw DecodeError("feature block: bad magic");
  uint32_t count = get_le32(p + 4);
  uint32_t len = get_le32(p + 8);
  if (uint64_t(len) + 16 != bytes.size()) throw DecodeError("feature block: length mismatch");
  if (count > kMaxCount) throw DecodeError("feature block: too many features");
  if (crc32(p + 12, len) != get_le32(p + 12 + len)) throw DecodeError("feature block: checksum mismatch");

  Reader r(p + 12, len);
  std::vector<Feature> out;
  out.reserve(count);
  for (uint32_t k = 0; k < count; ++k) {
    Feature f;
    f.id = r.varint();
    uint8_t kind = r.byte();
    if (kind < 1 || kind > 5) throw DecodeError("feature block: unknown kind");
    f.kind = Kind(kind);
    f.klass = r.byte();
    uint64_t w = r.varint();
    if (w > 0xFFFFFFFFu) throw DecodeError("feature block: width out of range");
    f.width = uint32_t(w);
    f.node_a = r.varint();
    f.node_b = r.varint();
    uint64_t nl = r.varint();
    if (nl > kMaxName) throw DecodeError("feature block: name too long");
    f.name = r.bytes(size_t(nl));
    uint64_t np = r.varint();
    if (np == 0 || np > kMaxPoints) throw DecodeError("feature block: bad part count");
    int64_t px = 0, py = 0;
    uint64_t total = 0;
    for (uint64_t j = 0; j < np; ++j) {
      uint64_t n = r.varint();
      total += n;
      if (n == 0 || total > kMaxPoints) throw DecodeError("feature block: bad point count");
      std::vector<Point> part;
      part.reserve(size_t(n));
      for (uint64_t q = 0; q < n; ++q) {
        px += r.zigzag();
        py += r.zigzag();
        if (px < 0 || py < 0 || px > (int64_t(1) << 27) || py > (int64_t(1) << 27))
          throw DecodeError("feature block: coordinate outside the world");
        part.push_back({int32_t(px), int32_t(py)});
      }
      f.parts.push_back(std::move(part));
    }
    std::string why = validate_feature(f);
    if (!why.empty()) throw DecodeError("feature block: feature " + std::to_string(f.id) + ": " + why);
    out.push_back(std::move(f));
  }
  if (!r.done()) throw DecodeError("feature block: trailing bytes");
  return out;
}

}  // namespace tc
