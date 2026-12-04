// tcbench: measures what can be measured and reports every budget in
// bench/budgets.json as MET, MISSED, NOT ELIGIBLE or BLOCKED.
//
//   tcbench --profile dev|ci|full [--budgets bench/budgets.json] [--threads 4]
#include <atomic>
#include <cstring>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <thread>

#include "args.h"
#include "feature/codec.h"
#include "gen/world.h"
#include "json/json.h"

using namespace tc;

namespace {

constexpr double kFullFeatures = 1917963189.0;

double seconds_since(std::chrono::steady_clock::time_point t0) {
  return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

// Features per second generating the profile on `threads` threads.
double measure_generator(const Profile& p, int threads, uint64_t& features) {
  World w;
  std::atomic<int> next{0};
  std::atomic<uint64_t> total{0};
  auto t0 = std::chrono::steady_clock::now();
  std::vector<std::thread> pool;
  for (int t = 0; t < threads; ++t)
    pool.emplace_back([&] {
      std::vector<Feature> buf;
      uint64_t mine = 0;
      for (int r; (r = next++) < p.win.cells;)
        for (int c = 0; c < p.win.cells; ++c) {
          buf.clear();
          w.cell(p.win.cx0 + c, p.win.cy0 + r, kMaskAll, buf);
          mine += buf.size();
        }
      total += mine;
    });
  for (auto& th : pool) th.join();
  features = total;
  return double(total) / seconds_since(t0);
}

// MB/s of encoded bytes through encode + decode on one thread.
double measure_codec(const Profile& p) {
  World w;
  std::vector<std::vector<Feature>> cells;
  int n = std::min(p.win.cells, 32);
  for (int r = 0; r < n; ++r)
    for (int c = 0; c < n; ++c) {
      cells.emplace_back();
      w.cell(p.win.cx0 + c, p.win.cy0 + r, kMaskAll, cells.back());
    }
  uint64_t bytes = 0, checksum = 0;
  auto t0 = std::chrono::steady_clock::now();
  for (int rep = 0; rep < 3; ++rep)
    for (const auto& fs : cells) {
      std::string b = encode_block(fs);
      bytes += b.size();
      checksum += decode_block(b).size();
    }
  double s = seconds_since(t0);
  if (checksum == 0) std::fprintf(stderr, "tcbench: codec produced nothing\n");
  return double(bytes) / s / 1e6;
}

}  // namespace

int main(int argc, char** argv) {
  try {
    Args a(argc, argv);
    Profile p = profile_by_name(a.get("profile", "dev"));
    int threads = int(a.num("threads", 4));
    std::ifstream in(a.get("budgets", "bench/budgets.json"));
    if (!in) throw std::runtime_error("cannot read budgets file");
    std::stringstream ss;
    ss << in.rdbuf();
    json::Value doc = json::parse(ss.str());

    unsigned cores = std::thread::hardware_concurrency();
    bool target_machine = cores == 4;
    std::printf("tcbench: profile %s, %d threads, %u cores on this machine%s\n", p.name.c_str(), threads, cores,
                target_machine ? "" : " (not the 4-core target: numbers are indicative)");

    uint64_t gen_features = 0;
    double gen_rate = measure_generator(p, threads, gen_features);
    double codec = measure_codec(p);

    int met = 0, total = 0;
    for (const auto& b : doc["budgets"].items()) {
      total++;
      std::string id = b["id"].as_string(), name = b["name"].as_string(), unit = b["unit"].as_string();
      std::string measure = b["measure"].is_null() ? "" : b["measure"].as_string();
      double target = b["target"].as_number();
      bool want_max = b["direction"].as_string() == "max";
      char status[160];
      if (measure.empty()) {
        std::snprintf(status, sizeof status, "BLOCKED by %s", b["task"].as_string().c_str());
      } else {
        double value = 0;
        bool eligible = target_machine;
        if (measure == "generator") {
          value = kFullFeatures / gen_rate;  // projected seconds for the whole world
          eligible = eligible && p.full_scale;
        } else {
          value = codec;  // scale independent
        }
        bool ok = want_max ? value <= target : value >= target;
        const char* verdict = !eligible ? (ok ? "NOT ELIGIBLE (would meet)" : "NOT ELIGIBLE (would miss)") : (ok ? "MET" : "MISSED");
        if (eligible && ok) met++;
        std::snprintf(status, sizeof status, "%s: %.1f %s", verdict, value, unit.c_str());
        if (measure == "generator" && !p.full_scale) {
          size_t len = std::strlen(status);
          std::snprintf(status + len, sizeof status - len, " projected from %llu features at %.2f M/s",
                        (unsigned long long)gen_features, gen_rate / 1e6);
        }
      }
      std::printf("  %s %-58s %s %g %-7s %s\n", id.c_str(), name.c_str(), want_max ? "<=" : ">=", target, unit.c_str(), status);
    }
    std::printf("budgets met: %d / %d\n", met, total);
    return 0;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "tcbench: %s\n", e.what());
    return 1;
  }
}
