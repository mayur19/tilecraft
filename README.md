# Tilecraft

Tilecraft is a map server for very large maps. It takes a world of nearly two
billion features (roads, buildings, rivers, land parcels and labels) and turns
it into a map you can pan and zoom in the browser, from the whole country
down to individual buildings. Edits to the map are meant to show up within a
second, without rebuilding anything.

The world is generated from a seed, so there is no map data to download and
every test can be reproduced exactly. The generator, the feature format, the
reference renderer and all the checks are in place. The tile engine itself,
the part that makes this fast, is mostly still to be written.

## Stack

- **Engine and tools:** C++20, built with CMake. No third-party libraries: the
  spatial index, tile encoder, simplifier, label placer, HTTP server, PNG
  writer and JSON reader are all written here.
- **Map page:** TypeScript compiled with `tsc` (the only dev dependency),
  drawing on a canvas. No map library.
- **Runs on:** a 4-core Linux or macOS machine with 16 GB of RAM and no GPU.
  Nothing needs the internet.

## Where things stand

| Area | Done | Pending |
|------|------|---------|
| Feature model and block format | Feature types, checksummed binary blocks, strict decoder | On-disk store, compression, lookup by id (TC-1301 to TC-1312) |
| World generator | Seeded, cell-independent world: streets with shared junction nodes, parcels, buildings, rivers, labels; dev digest pinned | Curved roads, lakes, railways, courtyards (TC-101 to TC-112) |
| Reference rasteriser | 4x4-sample renderer with integer blending, zoom rules, raster comparison with tolerance; hand-worked fixtures | A faster scanline version proven identical (TC-703) |
| Checks | Geometry validity, road connectivity, label overlap and edge agreement, greedy reference placement | Cross-tile topology, road crossings, faster checkers (TC-1201 to TC-1212) |
| Spatial index | - | Everything (TC-201 to TC-212) |
| Tile pipeline | - | Clipping, quantisation repair, merging, low-zoom layers, the full pipeline (TC-301 to TC-315) |
| Simplification | - | Everything (TC-401 to TC-412) |
| Tile format | - | Encoder, decoder, browser decoder (TC-501 to TC-512) |
| Labels | Box rules and the reference placer used for grading | Real placement (TC-601 to TC-612) |
| Serving | Small HTTP server: reference raster tiles, world info, 501 for engine tiles | Event-driven server, caches, coalescing, throughput (TC-801 to TC-813) |
| Live edits | Edit type only | Everything (TC-901 to TC-912) |
| Browser map | Pan and zoom over reference tiles; engine mode reports what is missing | Vector renderer, smooth zoom, picking, edit refresh (TC-1001 to TC-1012) |
| Bench | Budgets file, harness that measures the generator and codec and reports the rest as blocked | Load generator, request log, memory sampling (TC-1101 to TC-1112) |

`docs/TASKS.md` has 160 tasks in 13 milestones: 27 S, 65 M, 51 L and 17 XL.

### Current numbers

From `make conform` on the dev profile (300 tiles across ten zooms, 32 label
groups):

| Check | Engine | Naive baseline |
|-------|--------|----------------|
| Raster matches the reference | 0 / 300 (blocked by TC-310) | 223 / 300 |
| Geometry valid | 0 / 300 (blocked by TC-310) | 30 / 300 |
| Road junctions intact | 0 / 300 (blocked by TC-310) | 300 / 300 |
| Labels placed correctly | 0 / 32 (blocked by TC-310) | 0 / 32 |

The baseline just rounds every source feature to tile units, without clipping,
simplifying or placing labels. It is not part of the engine. It is there to
show what the checkers catch: it fails mostly on coordinates far outside the
tile and on lines that collapse to a single point at low zoom.

Budgets (`bench/budgets.json`, 12 in total): **0 met**. Two can be measured
today and both miss. Generating the whole world took 126 s on 8 threads
(a full `make count PROFILE=full` run) against a budget of 30 s on 4 cores
(B01). Feature block encode plus decode runs at roughly 15-100 MB/s on one
core against 900 MB/s (B02). The other ten need the engine.
Any run on a profile smaller than full, or on a machine that isn't the 4-core
target, is reported as NOT ELIGIBLE.

## The bar

- **Data:** the full profile has 1,917,963,189 features. Any region can be
  generated on its own and matches the same region of a full run.
- **Raster:** every engine tile, rendered with the reference rasteriser, must
  match the source features rendered directly, within the tolerance in
  SPEC 6.4.
- **Geometry:** every tile passes the validity checks in SPEC 7.1. No
  self-intersections, no overlapping buildings, and roads still meet exactly
  at their junctions (SPEC 7.2).
- **Labels:** no overlaps, the same box in every tile a label touches, and at
  least 95% of what the greedy reference manages (SPEC 7.3).
- **Speed:** tiles served in under 50 ms at the 95th percentile on the full
  profile, and edits visible in under a second with 200 clients panning
  (budgets B04 and B09).

## Running it

```sh
make test                    # unit tests
make conform                 # grade the engine on the dev profile
./build/tcconform --subject baseline   # grade the naive baseline instead
make bench                   # budgets (PROFILE=full for real numbers)
make count PROFILE=ci        # feature counts for a profile
make serve                   # map page on http://127.0.0.1:8710/
./build/tcraster --z 14 --out tile.png  # one reference tile as PNG
```

`make serve` needs `tsc` on the path for the map page.

## Layout

```
src/common     hashing, CRC, PNG, notimpl
src/feature    feature model and block codec
src/gen        world generator
src/raster     reference rasteriser and comparison
src/check      validity, connectivity and label checks
src/engine     engine entry points (mostly stubs), source gathering, baseline
src/server     HTTP server
tools/         tcgen, tcraster, tcconform, tcbench, tilecraftd
tests/         unit tests and hand-worked fixtures
bench/         budgets
web/           map page
docs/          SPEC.md, TASKS.md
```

## Licence

MIT, see `LICENSE`.
