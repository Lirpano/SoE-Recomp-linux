# Widescreen: how it works (2026-12-28)

Status: implemented in `src/ws_map.c`. Verified on the USA ROM through the
intro only (new game up to the lab after the machine).

## Map format
- `$7E:08EE` map width in 16x16 cells.
- `$7F:0000` one word per cell, row-major: offset of a record in bank `$7F`.
- Record: word 0 = BG1 tilemap entry, word 1 = BG2 tilemap entry.
- BG1 scroll `$7E:010E/$0110`, BG2 scroll `$7E:0112/$0114`.
- BG1 and BG2 use 16x16 tiles, so one map cell is one tilemap entry.

## Where this comes from
- `$90:999C` (rows) and `$90:99FB` (columns) build the scroll strips in
  `$7E:08FA/$093A` (columns) and `$097A/$09BA` (rows).
- `$80:840B` DMAs the strips to VRAM.

## What the port does
Before each frame is drawn, it compares the map decode with the on-screen
tilemap. If more than 10% of cells differ (menus, loading), no side areas are
shown. Otherwise the side columns are filled from the map. Margins never go
past a map edge; unused columns are black.

## Still to check
- Areas after the intro, boss rooms, and rooms with special effects.
- Sprites entering or leaving the side areas (the game may hide them there).
- 16:10, and the OpenGL renderer with the HD-2D shader (tests used the
  software renderer).
