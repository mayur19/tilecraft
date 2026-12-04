# Tilecraft specification

This document says what a correct Tilecraft is. Where it gives a number, the
checkers and the bench use that number. Section numbers are referenced from
the code.

## 1. Scope

Tilecraft serves a generated world of about 1.9 billion map features as
vector tiles at zoom 0 to 16, renders them in the browser, and applies edits
live. Everything is generated from a seed; there is no external map data.

The hard parts, and the reason the checks below exist:

- finding a tile's features among billions without scanning,
- cutting and simplifying shapes without breaking them (no self-crossings,
  no overlapping buildings, roads that still meet at their junctions),
- placing labels so none overlap and neighbouring tiles agree,
- making an edit visible everywhere within a second while clients keep panning.

## 2. Feature model

### 2.1 Coordinates

World units are integers, 1 unit = 1 cm. The world is a square of 2^27 units
(about 1,342 km) with the origin at the north-west corner; y grows southwards.

### 2.2 Kinds

| Kind | Geometry | Attributes |
|------|----------|------------|
| parcel | polygon | - |
| river | line | width (cm) |
| building | polygon | - |
| road | line | class (arterial or local), width (cm), node at each end |
| label | one point | class (street or place), priority, text |

Every feature has a 64-bit id: `cell index << 24 | kind code << 20 | sequence`.
The cell index is `cy * 8192 + cx`.

### 2.3 Geometry rules

- Polygon rings have at least 3 points, no repeated closing point, non-zero
  area, and are simple. The outer ring has positive orientation: the sum of
  `x[i]*y[i+1] - x[i+1]*y[i]` is positive (clockwise on screen).
- Lines have at least 2 points and a non-zero width.
- Labels have exactly one point and non-empty text of at most 256 bytes.
- Roads that meet share a node id, and every road with a node id ends exactly
  at the node's position.
- Buildings never overlap each other, and no building or parcel comes within
  half a river's width of the river's centre line.

## 3. Feature blocks

A feature block is the unit of storage and transfer for source features.

```
"TCF1"  u32 count  u32 body_length  body  u32 crc32(body)      (little endian)
body: per feature
  varint id, u8 kind, u8 class, varint width, varint node_a, varint node_b,
  varint name_length, name bytes, varint part_count,
  per part: varint point_count, per point: zigzag dx, zigzag dy
```

Coordinates are deltas from the previous point of the same feature (the first
point of a feature is relative to 0,0). Decoders reject: wrong magic, length
mismatch, checksum mismatch, unknown kind, counts above the limits (2^24
features, 2^20 points per feature, 256-byte names), coordinates outside the
world, features that break section 2.3 geometry rules, and trailing bytes.

The on-disk store layout (section 3.4) is defined by TC-1301 and TC-1309.

## 4. World generator

### 4.1 Grid and profiles

The world is an 8192 x 8192 grid of cells, each 2^14 units (163.84 m) square.
A cell is generated from `(seed, cx, cy)` alone. Profiles are windows onto the
same world:

| Profile | Window (cells) | Features | Use |
|---------|----------------|----------|-----|
| dev | 64 x 64 from (6592, 5568) | 683,711 | unit tests, quick runs |
| ci | 512 x 512 from (6368, 5344) | 20,146,864 | sweeps |
| full | 8192 x 8192 | 1,917,963,189 | budgets |

Full-profile counts by kind: 366,253,504 parcels, 196,608 river pieces,
581,776,156 buildings, 475,006,828 arterial pieces, 430,611,528 local street
pieces and 64,118,565 labels, with 7,409,105,830 points in total.

### 4.2 Urban intensity

A three-octave value noise over the cell grid (spacings 512, 128 and 32
cells) gives an urban intensity in [0, 1]. It sets the number of interior
streets per cell (1 to 3 each way), lot sizes and how many lots get buildings.

### 4.3 Streets and nodes

Cell edges are arterials (16 m wide). Each cell owns its north and west edges
(and its east and south edges at the edge of the world). Interior streets run
the whole cell, are 8 m wide and wiggle sideways by up to 1.5 m. Every place
where a street meets an arterial is a node on the arterial, so arterials are
split into pieces at every junction. Streets from the two cells on either side
of an edge meet it at points of opposite parity, so two junctions never
coincide.

Node ids: corners `3<<60 | lattice index`, junctions `2<<60 | cell<<8 |
side<<4 | i`, interior crossings `1<<60 | cell<<8 | i<<4 | j`.

### 4.4 Blocks, parcels and buildings

Each block between streets becomes one parcel, inset 9 m from arterials and
5 m from streets. Parcels are split into lots (9 m to 30 m depending on urban
intensity) and each lot gets a building with probability 0.25 to 0.95.
Buildings are rectangles (70%), L-shapes (20%) or rectangles rotated by up
to about 20 degrees (10%). Rotations use rational angles so no trigonometry
is needed.

### 4.5 Rivers

24 rivers cross the world from west to east. A river's centre line is a sum of
three octaves of smooth value noise; its width (20 m to 150 m) varies slowly.
Each river is stored as one piece per cell column, owned by the cell where the
piece starts; neighbouring pieces share their end points exactly. Blocks
within half a width plus 30 m of a river are left empty.

### 4.6 Labels

Some interior streets get a street label (priority 100-499); some cells get a
place label (priority 600-999, more likely in dense areas). Names are built
from invented syllables.

### 4.7 Determinism

The generator uses only integer arithmetic and the four basic floating point
operations, compiled with `-ffp-contract=off`, and no maths library calls,
so a given seed produces identical bytes on every platform. The dev profile's
digest is pinned in `tests/test_gen.cpp`.

## 5. Tiles

### 5.1 Pyramid

Zoom 0 to 16. A tile at zoom z covers 2^(27-z) world units; zoom 13 tiles are
exactly one cell. Tiles are addressed `(z, x, y)` from the north-west.

### 5.2 Tile units

Each tile has 4096 units per side. A world coordinate maps to tile units by
`round_half_up((w - origin) * 4096 / 2^(27-z))`, computed exactly in integers
(`to_tile_units`). Every implementation must use exactly this rule; road
nodes are compared at exact tile-unit positions.

### 5.3 Clipping and buffer

Tile geometry must lie within a 256-unit buffer around the tile
(-256 to 4352). Features that extend further are clipped (TC-301).

### 5.4 Simplification

Simplified geometry stays within 4 tile units (a quarter of a pixel) of the
source. Road nodes are kept exactly. Simplification never creates a
self-intersection, an overlap between buildings or a split node (section 7).

### 5.5 Merging

Road pieces of the same class may be merged into longer lines. A node that
ends up inside a merged line counts as two road ends (section 7.2).

### 5.6 Wire format

Defined by TC-501 and TC-503. The largest encoded tile must stay under 512 KiB
(budget B10).

## 6. Reference rasteriser

### 6.1 Style

| Feature | Colour | Width |
|---------|--------|-------|
| background | 242, 239, 233 | - |
| parcel | 226, 221, 211 | fill |
| river | 160, 200, 228 | its width, at least 1 px |
| building | 196, 182, 170 | fill |
| local road | 255, 255, 255 | its width, at least 1 px |
| arterial | 247, 214, 120 | its width, at least 1.5 px |

Painter order: parcels, rivers, buildings, local roads, arterials; ties by id.
Labels are never rasterised; they are checked as boxes (section 7.3).

### 6.2 Zoom rules

Rivers at every zoom; arterials from z7; local roads from z12; parcels and
buildings from z14; place labels from z10; street labels from z15.

### 6.3 Sampling

Each pixel is tested at 4 x 4 points at `(i + (s + 0.5) / 4)`. Polygons use the
even-odd rule. Lines cover a point within half their width of a segment
(butt caps at the two ends, round joins between segments). A feature covering
k of the 16 samples blends its colour as `(under * (16 - k) + colour * k + 8) / 16`
per channel, in integers.

### 6.4 Comparison

Two rasters match when at least 99.8% of pixels are within 8/255 on every
channel and no 8-connected group of more than 4 pixels differs by more than
64/255 on some channel.

## 7. Checks

### 7.1 Validity (every tile)

`COORD_RANGE` (outside the buffer), `TOO_FEW_POINTS`, `DUP_POINT`
(consecutive repeats or a ring that repeats its first point), `ZERO_AREA`,
`SELF_INTERSECTION` (any two non-adjacent edges touch, or adjacent edges fold
back), `ORIENTATION`, `ZERO_WIDTH`, `BUILDING_OVERLAP` (interiors overlap;
sharing an edge is allowed).

### 7.2 Connectivity

For every road node of degree 2 or more that falls inside the tile, the roads
that meet there in the source must still meet at the node's exact tile-unit
position: endpoints count one, interior vertices of merged roads count two,
and the total must reach the node's degree.

### 7.3 Labels

Boxes are centred on the anchor: width `(chars * em * 6 + 9) / 10 + 4` px and
height `em * 12 / 10 + 2` px, with em 12 px for street labels and 16 px for
place labels, at 16 tile units per pixel. Across a 2 x 2 group of tiles: no
two boxes overlap, a label that appears in several tiles has the same global
box in each, and at least 95% as many labels are placed as the greedy
reference places with anchors in the group.

### 7.4 Sampling

`tcconform` picks tiles with a seeded generator at zooms 0, 4, 7, 9, 11-16 and
label groups at zooms 10, 12, 15 and 16, all inside the profile window. Label
groups where the reference places nothing are skipped.

## 8. Live edits

An edit inserts, replaces or deletes one feature. Once the edit call returns,
every tile that the edit changes must reflect it within 1 second (B09), while
200 simulated clients keep panning. A tile is always rendered against a single
edit version: it never shows part of an edit.

## 9. Budgets

`bench/budgets.json` lists 12 budgets. A budget counts only when measured on
the full profile on a 4-core machine with correct output; `tcbench` labels
everything else NOT ELIGIBLE.

## 10. HTTP API

| Route | Answer |
|-------|--------|
| `GET /api/world` | profile, window, cell size, world size, max zoom |
| `GET /ref/{z}/{x}/{y}.png` | reference raster |
| `GET /tiles/{z}/{x}/{y}` | engine vector tile (501 with the task id until TC-801) |
