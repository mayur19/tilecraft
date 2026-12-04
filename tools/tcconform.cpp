// tcconform: grades tiles against the reference (docs/SPEC.md section 7).
//
//   tcconform --profile dev [--tiles 30] [--seed 1] [--subject engine|baseline] [--json out.json]
//
// For a seeded sample of tiles at every zoom it checks
//   raster        engine tile rendered vs source rendered, within tolerance
//   validity      every geometry rule in SPEC 7.1
//   connectivity  road graph nodes kept intact (SPEC 7.2)
// and for 2x2 tile groups at label zooms
//   labels        no overlaps, consistent across edges, >= 95% of reference count
//
// The subject defaults to the engine. "baseline" grades the naive quantiser
// in src/engine/baseline.cpp instead, which shows what the checkers catch.
#include <chrono>
#include <cstdio>
#include <map>
#include <set>
#include <string>

#include "args.h"
#include "check/labels.h"
#include "check/tilecheck.h"
#include "common/notimpl.h"
#include "common/rng.h"
#include "engine/baseline.h"
#include "engine/engine.h"
#include "engine/gather.h"
#include "json/json.h"
#include "raster/compare.h"

using namespace tc;

namespace {

struct Tally {
  int pass = 0, total = 0;
  std::map<std::string, int> blocked;
  std::map<std::string, int> failures;
  void add(bool ok) { total++; if (ok) pass++; }
  void block(const std::string& task) { total++; blocked[task]++; }
};

const int kZooms[] = {0, 4, 7, 9, 11, 12, 13, 14, 15, 16};
const int kLabelZooms[] = {10, 12, 15, 16};

struct TileRef {
  int z, x, y;
};

TileRef pick(const Window& w, int z, Rng& r) {
  // Tiles at zoom z that overlap the window.
  int64_t side = int64_t(1) << (kWorldLog2 - z);
  int64_t lo_x = int64_t(w.cx0) * kCell / side, hi_x = (int64_t(w.cx0 + w.cells) * kCell - 1) / side;
  int64_t lo_y = int64_t(w.cy0) * kCell / side, hi_y = (int64_t(w.cy0 + w.cells) * kCell - 1) / side;
  return {z, int(lo_x + r.below(uint32_t(hi_x - lo_x + 1))), int(lo_y + r.below(uint32_t(hi_y - lo_y + 1)))};
}

Tile subject_tile(const std::string& subject, Engine& eng, const std::vector<Feature>& src, TileRef t) {
  if (subject == "baseline") return baseline_tile(src, t.z, t.x, t.y);
  return eng.render_tile(t.z, t.x, t.y);
}

void print(const char* name, const Tally& t) {
  std::printf("  %-13s %6d / %-6d", name, t.pass, t.total);
  for (auto& [task, n] : t.blocked) std::printf("  blocked by %s (%d)", task.c_str(), n);
  int shown = 0;
  for (auto& [code, n] : t.failures) {
    if (shown++ == 0) std::printf("  failures:");
    std::printf(" %s=%d", code.c_str(), n);
  }
  std::printf("\n");
}

json::Value to_json(const Tally& t) {
  json::Value v = json::Value::object();
  v.set("pass", json::Value::number(t.pass));
  v.set("total", json::Value::number(t.total));
  json::Value b = json::Value::object();
  for (auto& [task, n] : t.blocked) b.set(task, json::Value::number(n));
  v.set("blocked", b);
  json::Value f = json::Value::object();
  for (auto& [code, n] : t.failures) f.set(code, json::Value::number(n));
  v.set("failures", f);
  return v;
}

}  // namespace

int main(int argc, char** argv) {
  try {
    Args a(argc, argv);
    Profile p = profile_by_name(a.get("profile", "dev"));
    int per_zoom = int(a.num("tiles", 30));
    int groups = int(a.num("label-groups", 8));
    std::string subject = a.get("subject", "engine");
    if (subject != "engine" && subject != "baseline") throw std::invalid_argument("--subject must be engine or baseline");
    Rng rng(hash(uint64_t(a.num("seed", 1)), 0x434F4E46));
    World world;
    Engine eng({"", 4});
    Tally raster, validity, connectivity, labels;
    auto t0 = std::chrono::steady_clock::now();

    for (int z : kZooms) {
      for (int k = 0; k < per_zoom; ++k) {
        TileRef t = pick(p.win, z, rng);
        auto src = gather_tile_source(world, p.win, t.z, t.x, t.y);
        Tile tile;
        try {
          tile = subject_tile(subject, eng, src, t);
        } catch (const NotImplemented& e) {
          raster.block(e.task());
          validity.block(e.task());
          connectivity.block(e.task());
          continue;
        }
        Image want = render(src, tile_view(t.z, t.x, t.y), t.z);
        Image got = render_tile_features(tile);
        CompareResult cr = compare(want, got);
        raster.add(cr.pass);
        if (!cr.pass) raster.failures["RASTER"]++;

        auto v = check_tile(tile);
        validity.add(v.empty());
        std::set<std::string> codes;
        for (auto& x : v) codes.insert(x.code);
        for (auto& c : codes) validity.failures[c]++;

        auto cv = check_connectivity(tile, expected_nodes(src, t.z, t.x, t.y));
        connectivity.add(cv.empty());
        if (!cv.empty()) connectivity.failures["NODE_SPLIT"]++;
      }
    }

    for (int z : kLabelZooms) {
      for (int g = 0; g < groups; ++g) {
        // Only groups where the reference places at least one label are graded.
        auto wanted = [&](TileRef t, const std::vector<Feature>& cand) {
          int64_t lo_x = int64_t(t.x) * kTileExtent, lo_y = int64_t(t.y) * kTileExtent, n = 0;
          for (auto& b : place_labels_reference(cand, z)) {
            int64_t ax = (b.x0 + b.x1) / 2, ay = (b.y0 + b.y1) / 2;
            if (ax >= lo_x && ay >= lo_y && ax < lo_x + 2 * kTileExtent && ay < lo_y + 2 * kTileExtent) n++;
          }
          return n;
        };
        TileRef t = pick(p.win, z, rng);
        auto cand = gather_labels(world, p.win, z, t.x, t.y, t.x + 1, t.y + 1);
        int64_t want = wanted(t, cand);
        for (int tries = 0; want == 0 && tries < 50; ++tries) {
          t = pick(p.win, z, rng);
          cand = gather_labels(world, p.win, z, t.x, t.y, t.x + 1, t.y + 1);
          want = wanted(t, cand);
        }
        std::vector<Tile> tiles;
        bool blocked = false;
        try {
          for (int dy = 0; dy < 2; ++dy)
            for (int dx = 0; dx < 2; ++dx) {
              Tile tl;
              tl.z = z; tl.x = t.x + dx; tl.y = t.y + dy;
              if (subject == "engine") tl = eng.render_tile(z, t.x + dx, t.y + dy);
              tiles.push_back(std::move(tl));
            }
        } catch (const NotImplemented& e) {
          labels.block(e.task());
          blocked = true;
        }
        if (blocked) continue;
        LabelReport lr = check_labels(tiles);
        bool complete = lr.placed * 100 >= want * 95;
        labels.add(lr.pass && complete);
        if (lr.overlaps) labels.failures["OVERLAP"]++;
        if (lr.inconsistent) labels.failures["INCONSISTENT"]++;
        if (!complete) labels.failures["TOO_FEW"]++;
      }
    }

    double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("tcconform: subject %s, profile %s, %d tiles per zoom, %d label groups per zoom (%.1f s)\n",
                subject.c_str(), p.name.c_str(), per_zoom, groups, secs);
    print("raster", raster);
    print("validity", validity);
    print("connectivity", connectivity);
    print("labels", labels);

    std::string out = a.get("json", "");
    if (!out.empty()) {
      json::Value v = json::Value::object();
      v.set("subject", json::Value::string(subject));
      v.set("profile", json::Value::string(p.name));
      v.set("raster", to_json(raster));
      v.set("validity", to_json(validity));
      v.set("connectivity", to_json(connectivity));
      v.set("labels", to_json(labels));
      FILE* f = std::fopen(out.c_str(), "w");
      if (!f) throw std::runtime_error("cannot write " + out);
      std::fputs(json::dump(v).c_str(), f);
      std::fclose(f);
    }
    return 0;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "tcconform: %s\n", e.what());
    return 1;
  }
}
