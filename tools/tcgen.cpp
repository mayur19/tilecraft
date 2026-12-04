// tcgen: inspect the generated world.
//
//   tcgen count  --profile P [--threads N]    feature counts per kind
//   tcgen digest --profile P                  64-bit digest of every cell's encoded block
//   tcgen cell   --cx X --cy Y                print one cell's features
//   tcgen map    --profile P                  ASCII map of urban intensity
#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>
#include <vector>

#include "args.h"
#include "common/crc32.h"
#include "feature/codec.h"
#include "gen/world.h"

using namespace tc;

namespace {

struct Counts {
  uint64_t by_kind[7] = {};
  uint64_t points = 0;
  uint64_t total() const { uint64_t t = 0; for (int k = 1; k < 7; ++k) t += by_kind[k]; return t; }
};

int index_of(const Feature& f) {
  if (f.kind == Kind::Road) return f.klass == kArterial ? 4 : 5;
  if (f.kind == Kind::Label) return 6;
  return int(f.kind);  // parcel 1, river 2, building 3
}

int count(const Profile& p, int threads) {
  World w;
  std::vector<Counts> per(static_cast<size_t>(threads));
  std::atomic<int> next_row{0};
  auto t0 = std::chrono::steady_clock::now();
  std::vector<std::thread> pool;
  for (int t = 0; t < threads; ++t)
    pool.emplace_back([&, t] {
      std::vector<Feature> buf;
      for (int r; (r = next_row++) < p.win.cells;) {
        for (int c = 0; c < p.win.cells; ++c) {
          buf.clear();
          w.cell(p.win.cx0 + c, p.win.cy0 + r, kMaskAll, buf);
          for (const auto& f : buf) {
            per[size_t(t)].by_kind[index_of(f)]++;
            for (const auto& part : f.parts) per[size_t(t)].points += part.size();
          }
        }
      }
    });
  for (auto& th : pool) th.join();
  double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  Counts c;
  for (const auto& x : per) { for (int k = 0; k < 7; ++k) c.by_kind[k] += x.by_kind[k]; c.points += x.points; }
  const char* names[7] = {"", "parcels", "rivers", "buildings", "arterial roads", "local roads", "labels"};
  std::printf("profile %s: %d x %d cells\n", p.name.c_str(), p.win.cells, p.win.cells);
  for (int k = 1; k < 7; ++k) std::printf("  %-15s %14llu\n", names[k], (unsigned long long)c.by_kind[k]);
  std::printf("  %-15s %14llu\n  %-15s %14llu\n", "features", (unsigned long long)c.total(), "points", (unsigned long long)c.points);
  std::printf("  generated in %.2f s on %d threads (%.2f M features/s)\n", secs, threads, c.total() / secs / 1e6);
  return 0;
}

int digest(const Profile& p) {
  World w;
  uint64_t h = 0xcbf29ce484222325ull, n = 0;
  std::vector<Feature> buf;
  for (int r = 0; r < p.win.cells; ++r)
    for (int c = 0; c < p.win.cells; ++c) {
      buf.clear();
      w.cell(p.win.cx0 + c, p.win.cy0 + r, kMaskAll, buf);
      n += buf.size();
      h = fnv1a(encode_block(buf), h);
    }
  std::printf("%s %016llx %llu\n", p.name.c_str(), (unsigned long long)h, (unsigned long long)n);
  return 0;
}

int cell(int cx, int cy) {
  World w;
  std::vector<Feature> buf;
  w.cell(cx, cy, kMaskAll, buf);
  std::printf("cell (%d, %d): urban %.3f, %d streets each way, %zu features\n", cx, cy, w.urban(cx, cy), w.lines(cx, cy), buf.size());
  for (const auto& f : buf) {
    size_t pts = 0;
    for (const auto& part : f.parts) pts += part.size();
    std::printf("  %016llx %-8s class %u width %u points %zu %s\n", (unsigned long long)f.id, kind_name(f.kind), f.klass,
                f.width, pts, f.name.c_str());
  }
  return 0;
}

int map(const Profile& p) {
  World w;
  const char* shades = " .:-=+*#%@";
  int step = std::max(1, p.win.cells / 96);
  for (int r = 0; r < p.win.cells; r += step * 2) {
    for (int c = 0; c < p.win.cells; c += step) std::putchar(shades[int(w.urban(p.win.cx0 + c, p.win.cy0 + r) * 9.99)]);
    std::putchar('\n');
  }
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  try {
    Args a(argc, argv);
    std::string cmd = a.positional(0, "count");
    if (cmd == "cell") return cell(int(a.num("cx", 4192)), int(a.num("cy", 4192)));
    Profile p = profile_by_name(a.get("profile", "dev"));
    if (cmd == "count") return count(p, int(a.num("threads", 4)));
    if (cmd == "digest") return digest(p);
    if (cmd == "map") return map(p);
    std::fprintf(stderr, "usage: tcgen count|digest|cell|map [--profile dev|ci|full]\n");
    return 2;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "tcgen: %s\n", e.what());
    return 1;
  }
}
