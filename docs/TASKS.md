# Tilecraft tasks

Everything still to build, grouped by milestone. Sizes are relative: S is small and self-contained, M is a solid piece of work, L touches several parts of the engine, XL is a project of its own. A task is done when its "done when" condition holds and `make test` and `make conform` pass.

Task IDs are referenced from the code (stubs throw `NotImplemented` with the ID) and from `bench/budgets.json`; a test fails if any referenced ID is missing here.

**160 tasks**: 27 S, 65 M, 51 L, 17 XL.

## M01 Feature store

Turn the generator's output into an on-disk store the engine can read without regenerating anything.

| ID | Task | Size | Needs |
|----|------|------|-------|
| TC-1301 | Write the on-disk feature store for a profile: cell-ordered feature blocks, a cell directory and a manifest with the profile, seed and digest. Done when `build_store` writes dev, ci and full and the full build fits the B03 budget together with the index. | XL | - |
| TC-1302 | Open a store read-only with memory-mapped blocks and a bounded block cache; report resident memory so B12 can be measured. | L | TC-1301 |
| TC-1303 | Parallel store builder: 4 worker threads, ordered writer, back-pressure so memory stays under 4 GiB during the full build. | L | TC-1301 |
| TC-1304 | Store verification command: re-read every block, check checksums, counts per kind and the digest against the generator. | M | TC-1301 |
| TC-1305 | Block compression: a simple LZ-style compressor written in the repo (no libraries), chosen per block, with a format version bump and round-trip tests. | L | TC-1301 |
| TC-1306 | Feature lookup by id in O(1) block reads (id encodes the cell; add an in-block offset table). | M | TC-1301 |
| TC-1307 | Store layout tuned for tile access: group cells by Z-order so a tile's cells are contiguous on disk; measure block reads per tile at each zoom. | L | TC-1301 |
| TC-1308 | Crash-safe store writes: temp files, fsync and atomic rename so an interrupted build never leaves a store that opens. | M | TC-1301 |
| TC-1309 | Store format document in SPEC section 3.4 with byte layouts, kept in step with the code by a test that parses the examples. | S | TC-1301 |
| TC-1310 | Incremental rebuild of one region of the store (used by edits replay and by tests that modify a few cells). | L | TC-1301, TC-901 |
| TC-1311 | Store statistics: features, points and bytes per kind and per zoom-visible set, written to the manifest and shown on /api/world. | M | TC-1301 |
| TC-1312 | Disk budget for the full profile documented and enforced: the full store plus index must fit in 120 GB. | M | TC-1301, TC-201 |

## M02 Spatial index

Find the features a tile needs without touching anything else.

| ID | Task | Size | Needs |
|----|------|------|-------|
| TC-201 | Build a disk-backed spatial index over the store (packed R-tree or a grid-of-grids, decided in a short design note in docs/). Done when the full build fits B03 and memory stays under 4 GiB while building. | XL | TC-1301 |
| TC-202 | Bulk loading by sorting on a space-filling curve; compare node fill and query cost against a naive insert build on the ci profile. | L | TC-201 |
| TC-203 | Per-zoom index levels: features enter only the levels where they are visible (SPEC 6.2), so low-zoom queries never see buildings. | L | TC-201 |
| TC-204 | Index page cache with a fixed memory cap and clock eviction; hit rates reported by the bench. | M | TC-201 |
| TC-205 | Window query: all features of a kind mask whose bounds reach a rectangle, with a result identical to a brute-force scan on 10,000 random rectangles. | L | TC-201 |
| TC-206 | Brute-force query oracle and a randomized test that compares index and oracle on dev and ci. | M | TC-205 |
| TC-207 | Query cost model: estimated pages per query from index statistics, used by the server to schedule expensive low-zoom tiles. | M | TC-205 |
| TC-208 | Index rebuild for one region after edits without a full rebuild. | L | TC-201, TC-901 |
| TC-209 | Long features (rivers, merged roads) indexed by part so a query does not pull a whole river for a corner of a tile. | M | TC-201 |
| TC-210 | Concurrent readers: lock-free reads of index pages while an edit commits a new root. | L | TC-201, TC-903 |
| TC-211 | Index file format documented and versioned; open refuses an index built for a different store digest. | S | TC-201 |
| TC-212 | Index benchmark: p50/p95/p99 query time by zoom on the full profile, written to bench results. | M | TC-205, TC-1101 |

## M03 Tile pipeline

From a tile address to a finished tile: query, clip, generalise, merge, label.

| ID | Task | Size | Needs |
|----|------|------|-------|
| TC-301 | Clip lines and polygons to the tile plus buffer (SPEC 5.3). Polygons stay closed and valid; lines are cut at the buffer edge with exact integer intersection rounding. | L | - |
| TC-302 | Clipping of polygons that wrap around the tile: no slivers along the buffer edge, no zero-area pieces, holes handled. | L | TC-301 |
| TC-303 | Quantise to tile units with the exact rounding rule of SPEC 5.2 and repair anything quantisation breaks (collapsed rings, duplicate points, folded spikes). | L | TC-301 |
| TC-304 | Drop features smaller than a pixel at their zoom in a way that keeps the raster within tolerance (small buildings may vanish, roads may not). | M | TC-303 |
| TC-305 | Road network merging: join connected road pieces of the same class into long lines, keeping every node of degree 3+ as a vertex. | L | TC-303 |
| TC-306 | Parcel and building aggregation at z14 where many tiny shapes would exceed the tile size budget: merge without crossing roads or rivers. | XL | TC-303 |
| TC-307 | River generalisation at low zoom: join pieces across cells, keep widths continuous, never let a river break into gaps at z0-z6. | L | TC-305 |
| TC-308 | Feature ordering inside the tile follows the painter rank of SPEC 6.1 so renderers can draw in one pass. | S | TC-301 |
| TC-309 | Tile assembly from per-cell partial results, so neighbouring tiles share work. | M | TC-301 |
| TC-310 | The full pipeline behind `Engine::render_tile`: index query, clip, quantise, simplify, merge, label. Done when tcconform passes raster, validity and connectivity on every sampled tile in dev and ci. | XL | TC-205, TC-301, TC-401, TC-305, TC-601 |
| TC-311 | Pipeline instrumentation: time spent per stage per tile, exported by the server and printed by tcbench. | M | TC-310 |
| TC-312 | Deterministic output: the same tile is byte-identical across runs and thread counts (tests at 1, 2 and 4 threads). | M | TC-310, TC-501 |
| TC-313 | Tile-edge seams: features cut by an edge render without visible seams when both tiles are drawn side by side (raster test over 2x2 tile mosaics). | L | TC-310 |
| TC-314 | Empty and ocean-like tiles answered from a shared empty tile without running the pipeline. | S | TC-310 |
| TC-315 | Low-zoom worst cases (z7-z9 tiles over whole cities of arterials): precomputed generalised layers so B06 is met. | XL | TC-305, TC-1301 |

## M04 Simplification

Remove detail without breaking anything the checkers look at.

| ID | Task | Size | Needs |
|----|------|------|-------|
| TC-401 | Topology-preserving line simplification to the tolerance of SPEC 5.4: nodes kept exactly, no new self-intersections, no new crossings with other features in the tile. | XL | - |
| TC-402 | Ring simplification for parcels and buildings: rings stay simple, keep their orientation, never collapse below 3 points; tiny rings dropped by TC-304 instead. | L | TC-401 |
| TC-403 | Shared-edge awareness: two features that share a boundary in the source still share it after simplification. | L | TC-401 |
| TC-404 | Conflict detection between simplified features using a tile-local segment grid; fall back to less simplification where needed. | L | TC-401 |
| TC-405 | Snap-rounding style repair after quantisation for the rare case where rounding creates a crossing. | XL | TC-303, TC-401 |
| TC-406 | Tolerance per zoom and kind measured against the raster tolerance: a table in SPEC 5.4 backed by a sweep over ci tiles. | M | TC-401, TC-702 |
| TC-407 | Property tests: random polylines and polygons, simplified at random tolerances, checked with check_tile. | M | TC-401 |
| TC-408 | Performance: simplify a z7 tile's arterials (60k segments) in under 10 ms on one core. | L | TC-401 |
| TC-409 | Simplification of wiggly local streets keeps the road's centre within half a pixel of the source at z12. | M | TC-401 |
| TC-410 | Document the algorithm and its guarantees in docs/simplify.md with worked examples. | S | TC-401 |
| TC-411 | Point reduction statistics per zoom in tcbench (points in vs points out). | S | TC-401, TC-1101 |
| TC-412 | Edge cases: zero-length segments, collinear runs, spikes, rings touching themselves at one vertex; each with a fixture. | M | TC-401 |

## M05 Tile format

A compact, versioned wire format for vector tiles.

| ID | Task | Size | Needs |
|----|------|------|-------|
| TC-501 | Tile encoder: layers per kind, zigzag delta commands, string table for labels, version header; enforces B10 (largest tile 512 KiB) and reports p95 size. | L | TC-310 |
| TC-502 | Strict tile decoder that rejects any corruption, used by tests, the bench and the browser port. | L | TC-501 |
| TC-503 | Format specification in SPEC 5.6 with byte-level examples and a golden tile checked into tests. | M | TC-501 |
| TC-504 | Round-trip property test: random tiles encode and decode to identical structures. | M | TC-502 |
| TC-505 | Fuzz-style mutation test: every single-byte change of 1,000 golden tiles is rejected or decodes to a valid tile. | M | TC-502 |
| TC-506 | Size optimisation: command packing, shared vertex runs for merged roads, measured on the ci profile. | L | TC-501 |
| TC-507 | Optional compression of tile bodies with the in-repo compressor; negotiated with the client by a request header. | M | TC-501, TC-1305 |
| TC-508 | TypeScript decoder for the browser with the same test vectors as the C++ decoder. | L | TC-502 |
| TC-509 | Placed labels carried in the tile with anchor, box and text so the browser does no placement of its own. | M | TC-501, TC-601 |
| TC-510 | Tile metadata: zoom, address, store digest, edit version, so clients can detect stale tiles. | S | TC-501 |
| TC-511 | Compatibility rule: decoders accept older minor versions; a test keeps a v1 golden tile decoding forever. | S | TC-503 |
| TC-512 | Size report per zoom (p50/p95/max) written by tcbench to results JSON. | S | TC-501, TC-1101 |

## M06 Labels

Place labels with no collisions and no disagreement between tiles.

| ID | Task | Size | Needs |
|----|------|------|-------|
| TC-601 | Collision-free label placement: no overlaps (SPEC 7.3), consistent across tile edges, at least 95% of the reference count in every graded group. | XL | TC-205 |
| TC-602 | Deterministic global placement order (priority, then id) computed per region so neighbouring tiles agree without talking to each other. | L | TC-601 |
| TC-603 | Label regions: tiles grouped into metatiles at each zoom with a halo, so a label near an edge is decided once. | L | TC-601 |
| TC-604 | Street label placement along the street (rotated box) instead of a horizontal box at the anchor, with an updated checker. | XL | TC-601 |
| TC-605 | Avoid placing labels over other labels' anchors and over river centre lines at z10-z12. | M | TC-601 |
| TC-606 | Label density control per zoom so z15/z16 tiles are not crowded; measured against the reference. | M | TC-601 |
| TC-607 | Text width from real glyph advances of a bundled open font instead of the fixed 0.6 em rule, with the checker updated to match. | L | TC-601 |
| TC-608 | Label stability while zooming: a label shown at z(n) stays at z(n+1) unless something of higher priority appears. | L | TC-602 |
| TC-609 | Placement performance: B11 (10 ms p95 for a z15 tile) on the full profile. | L | TC-601 |
| TC-610 | Label placement survives edits: an edit only re-places labels in the affected regions. | L | TC-601, TC-901 |
| TC-611 | Duplicate street names along one street placed at most once per 512 px. | M | TC-601 |
| TC-612 | Label debug overlay in the browser (boxes, priorities, rejected candidates). | M | TC-601, TC-1001 |

## M07 Raster parity

Engine tiles must look like the reference.

| ID | Task | Size | Needs |
|----|------|------|-------|
| TC-701 | Raster parity sweep: tcconform on 1,000 tiles per zoom on ci with a report of the worst tiles and their differences. | M | TC-310 |
| TC-702 | Diff images: write want/got/diff PNGs for failing tiles to out/ so failures can be looked at. | S | TC-310 |
| TC-703 | Faster reference rasteriser for large sweeps (scanline coverage) that is proven identical to the sampling rasteriser on 10,000 tiles. | XL | - |
| TC-704 | Multi-threaded tcconform with deterministic sampling and results. | M | TC-310 |
| TC-705 | Raster parity at tile seams using 2x2 mosaics (feeds TC-313). | M | TC-313 |
| TC-706 | Line join and cap parity: merged roads must render like the source pieces they replace. | L | TC-305 |
| TC-707 | Polygon aggregation parity: merged parcels/buildings stay within tolerance. | L | TC-306 |
| TC-708 | Styling table moved to a shared JSON style used by the reference, the engine and the browser. | M | - |
| TC-709 | Per-zoom styling rules (widths, minimum strokes, colours) with a z0-z16 visual contact sheet generated by a tool. | M | TC-708 |
| TC-710 | High-DPI tiles (512 px) for the browser with the same parity rules. | L | TC-310 |
| TC-711 | Parity budget in CI: tcconform on dev must stay at 100% on raster, validity and connectivity. | S | TC-310 |
| TC-712 | Raster tests for rivers crossing roads and buildings next to rivers at every zoom. | M | TC-310 |

## M08 Serving and cache

Serve tiles fast to many clients on four cores.

| ID | Task | Size | Needs |
|----|------|------|-------|
| TC-801 | Serve engine tiles at /tiles/{z}/{x}/{y} with ETags from the tile version; 501 disappears. | M | TC-310, TC-501 |
| TC-802 | Event-driven server with a fixed worker pool (no thread per connection), keep-alive and request timeouts. | XL | - |
| TC-803 | Tile cache in memory with a byte cap and frequency-aware eviction. | L | TC-801 |
| TC-804 | Disk tile cache for low zooms, invalidated by edit version. | M | TC-803 |
| TC-805 | Cold-cache path: prefetching neighbour tiles and store blocks so B07 (250 ms p95 cold) is met. | L | TC-803, TC-1302 |
| TC-806 | Request coalescing: concurrent requests for the same tile share one render. | M | TC-801 |
| TC-807 | Priority scheduling: visible-tile requests before prefetches; cancelled requests dropped early. | M | TC-802 |
| TC-808 | Throughput: B08 (1,500 tiles/s on 4 cores, mixed zooms) with the request log from TC-1103. | XL | TC-802, TC-803 |
| TC-809 | Backpressure and load shedding with 503 when queues exceed limits; never more than 6 GiB resident. | M | TC-802 |
| TC-810 | Metrics endpoint: latency histograms per zoom, cache hit rates, queue depths. | M | TC-802 |
| TC-811 | Graceful restart without dropping in-flight requests. | M | TC-802 |
| TC-812 | Server config file and validation (port, cache sizes, threads, store path). | S | TC-802 |
| TC-813 | HTTP correctness tests: malformed requests, slow clients, very long URLs, pipelined requests. | M | TC-802 |

## M09 Live edits

Edits show up everywhere within a second while people keep panning.

| ID | Task | Size | Needs |
|----|------|------|-------|
| TC-901 | Edit API: insert, replace and delete features; edits visible in every affected tile within 1 s (B09) while 200 clients pan. | XL | TC-310, TC-803 |
| TC-902 | Edit log: append-only, checksummed, replayed on start; the store plus log equals the edited world. | L | TC-1301 |
| TC-903 | Versioned reads: each tile is rendered against one edit version, never a mix of before and after. | XL | TC-902 |
| TC-904 | Affected tile computation for an edit at every zoom, including tiles whose labels or merged roads change. | L | TC-901 |
| TC-905 | Cache invalidation by edit version without flushing unaffected tiles. | M | TC-904, TC-803 |
| TC-906 | Push notifications to browsers (server-sent events) naming the tiles to refetch. | M | TC-901 |
| TC-907 | Edit validation: rejected edits that would break SPEC 2.3 rules or road connectivity, with error codes. | M | TC-901 |
| TC-908 | Edit reference model: apply edits to generated cells and re-run the reference raster, so tcconform can grade edited tiles. | L | TC-901 |
| TC-909 | Edit load harness: 200 panning clients plus a steady edit stream; measures time to visible for every edit. | L | TC-901, TC-1102 |
| TC-910 | Compaction: fold the edit log into the store in the background without blocking reads. | XL | TC-902, TC-1310 |
| TC-911 | Undo of the last edit by id. | M | TC-902 |
| TC-912 | Edit form in the browser for moving a parcel corner or deleting a building. | M | TC-901, TC-1001 |

## M10 Browser map

A map page that draws engine tiles itself.

| ID | Task | Size | Needs |
|----|------|------|-------|
| TC-1001 | Vector tile renderer on canvas: decode tiles with the TypeScript decoder and draw them with the shared style; matches the reference raster within tolerance in a Playwright test. | XL | TC-508, TC-708 |
| TC-1002 | Tile loading queue with cancellation and a memory cap. | M | TC-1001 |
| TC-1003 | Smooth fractional zoom and inertial panning. | L | TC-1001 |
| TC-1004 | Overzooming: draw z16 data at z17-z18 without new requests. | M | TC-1001 |
| TC-1005 | Label drawing from tile labels with no client-side placement. | M | TC-509, TC-1001 |
| TC-1006 | Feature picking: click shows the feature id, kind and attributes. | M | TC-1001 |
| TC-1007 | Side-by-side and swipe compare between engine and reference tiles. | M | TC-1001 |
| TC-1008 | Frame budget: 60 fps while panning at z14 on the target machine, measured with Playwright traces. | L | TC-1001 |
| TC-1009 | Live edit refresh from server-sent events. | S | TC-906, TC-1001 |
| TC-1010 | Accessibility: keyboard panning and zooming, visible focus, status announcements. | S | TC-1001 |
| TC-1011 | Browser decoder fuzz test shared with TC-505 vectors. | S | TC-508 |
| TC-1012 | Search box: jump to a place label by name (server-side prefix index). | L | TC-1001, TC-1306 |

## M11 Bench and load

Numbers that can be trusted.

| ID | Task | Size | Needs |
|----|------|------|-------|
| TC-1101 | Bench results file: every budget with value, profile, machine and eligibility, written as JSON and compared with the last run. | M | - |
| TC-1102 | Load generator with simulated panning clients (session model: pan, zoom, pause) that replays deterministic sessions. | L | TC-801 |
| TC-1103 | Mixed-zoom request log for the full profile derived from simulated sessions; checked into tests as a seed and generator, not as data. | M | TC-1102 |
| TC-1104 | Latency measurement from the client side with coordinated-omission correction. | M | TC-1102 |
| TC-1105 | Generator speed: B01 (whole world in 30 s on 4 cores) by removing per-cell allocations and caching neighbour lookups, output unchanged. | L | - |
| TC-1106 | Codec speed: B02 (900 MB/s encode+decode on one core) with no format change. | L | - |
| TC-1107 | Memory measurement of the server under load (peak RSS sampled every 100 ms). | S | TC-1102 |
| TC-1108 | Bench run script for the target machine that records hardware, kernel and core count. | S | TC-1101 |
| TC-1109 | Long soak test: 2 hours of load with edits; no memory growth, no errors. | M | TC-909, TC-1102 |
| TC-1110 | Profiling guide in docs/ with how to read pipeline stage timings. | S | TC-311 |
| TC-1111 | Budget regression gate: bench fails when an already-met budget regresses by more than 10%. | S | TC-1101 |
| TC-1112 | Tile size and point count distributions plotted to a static HTML report. | M | TC-1101 |

## M12 Checks and tooling

Make failures easy to find and hard to hide.

| ID | Task | Size | Needs |
|----|------|------|-------|
| TC-1201 | Validity checker speed: check_tile on a z7 tile in under 50 ms (segment grid instead of pairwise tests). | M | - |
| TC-1202 | Ring and line self-intersection checks with a sweep line so large merged features can be checked. | L | - |
| TC-1203 | Topology check across tiles: features that touch in the source still touch after clipping on both sides of an edge. | L | TC-310 |
| TC-1204 | Road crossing check: roads that do not cross in the source never cross in a tile. | L | TC-310 |
| TC-1205 | Building-road clearance check: simplification never pushes a building onto a road. | M | TC-310 |
| TC-1206 | River width continuity check across tiles at low zoom. | M | TC-307 |
| TC-1207 | tcconform options to grade one tile verbosely with every violation listed and diff images written. | S | TC-702 |
| TC-1208 | Golden tiles: a small set of engine tiles checked into tests once the engine passes, to catch unintended output changes. | S | TC-312 |
| TC-1209 | Generator invariants on the ci profile in a nightly test (well-formed, connected, dry buildings). | M | - |
| TC-1210 | Cross-platform determinism check: dev digest identical on Linux and macOS builds (CI matrix note). | S | - |
| TC-1211 | Label checker extended to rotated boxes for TC-604. | M | TC-604 |
| TC-1212 | Coverage of the checkers themselves: each violation code has a minimal failing fixture. | S | - |

## M13 World generator

Richer and harder test data, still fully generated.

| ID | Task | Size | Needs |
|----|------|------|-------|
| TC-101 | Curved arterials: cell-edge roads that bend, while junctions still meet exactly (rational arithmetic, no trigonometry). | L | - |
| TC-102 | Roundabouts and dual carriageways at selected corners with node ids kept unique. | L | TC-101 |
| TC-103 | Bridges and tunnels where roads cross rivers, with a layer attribute and rendering order rules. | M | - |
| TC-104 | Lakes and coastlines as large polygons with holes (islands), split by cell with shared boundaries. | XL | - |
| TC-105 | Buildings with courtyards (polygons with holes) at high urban intensity. | M | - |
| TC-106 | Railways crossing many cells with smooth curves and stations as labels. | L | - |
| TC-107 | Parcel subdivision into lots as separate features in dense areas. | M | - |
| TC-108 | Non-ASCII label text (accented and non-Latin invented names) with byte-length limits. | S | - |
| TC-109 | Profile `huge` with 4x the building density for stress tests (not a budget profile). | S | - |
| TC-110 | Generator documentation with pictures of each feature kind at z12-z16. | S | - |
| TC-111 | Seed sweep: 10 seeds generate valid worlds; the default seed stays pinned. | S | - |
| TC-112 | Feature attribute table (road names, building heights) stored per feature and carried into tiles. | M | TC-501 |
