# Pixel Editor's files

Pixel Editor (`apps/pixel`, DECISIONS V740-V749, V800-V829) writes plain files that
other programs can read without it: icons as text, sprites and tiles as
the bytes VERA shows, palettes as VERA's palette bytes. Nothing in them
is particular to Pixel Editor, so a C program, a BASIC program or a tool
on a PC can use them directly.

All numbers are bytes unless said otherwise. "VERA" is the X16's video
chip.

## Icons

### Colour icon: `icon.txt`

The text format of `tools/mkicons3.py` (the same one the repository's
programs use for their own icons, `icon3 = icon.txt` in `app.hdr`):

```
# comments start with '#'
icon Pixel Editor
................................   (32 rows of 32 characters)
....KKKKKKKKKKKKKKKKKKKKKKKK....
....Klllllllllllllllllllllll....
...
```

- `icon <name>` starts the icon; the 32 rows follow.
- `.` is a see-through pixel, `K` the ink (the theme's ink colour),
  `a` to `o` entries 1 to 15 of the icons' palette row
  (`tools/mkicons3.py`'s `PAL`).
- Lines end with a line feed.

### Small icon: `small.txt`

The same format with 16 rows of 16. Pixel Editor saves it beside the
colour icon: `icon.txt`'s small icon is `small.txt`; any other
`name.txt` has `name-small.txt`.

### GEOS icon: `icon.pbm`

The black and white 24 x 21 icon every GEOS file carries, as a plain
PBM picture (`P1`), the format `vpack.py` reads for `icon = icon.pbm`:

```
P1
# 24x21: Pixel Editor
24 21
000000000000000000000000
011111111111111111111110
...
```

`1` is ink. Saved as `name.pbm` beside `name.txt` when the GEOS icon was
drawn.

### Giving icons to a program

**File > Icons to a program** writes the icons into a program's `.cvt`
exactly as `vpack.py --icon3 icon.txt --icon16 small.txt` does
(docs/APPFORMAT.md; DECISIONS V133, V715): the old colour and small icons
are dropped, the small icon (165 bytes) and then the colour icon (658
bytes) are put at the end of the file, the `I3` mark and the colour
icon's offset go into the first block, and bits 3 and 5 of the info
block's flags are set (with `VRND` if the file had none). When the GEOS
icon was drawn it replaces the one in the info block (bytes 2-67: 3, 21,
`$BF` and its 63 bytes). The program's code and data are not changed.

**File > Icons from a program** reads them back: the colour icon, the
small icon (or the colour icon reduced when the file has none) and the
GEOS icon.

## Sprites and tiles: `.spr`, `.til`

The bytes VERA shows, one frame (sprite) or tile after another:

- Each frame is its rows, top first.
- Each row is `width x bits per pixel / 8` bytes. In a byte, the
  leftmost pixel is in the highest bits (as VERA reads them):
  - 8 bpp: one byte a pixel;
  - 4 bpp: two pixels a byte, the left one in bits 4-7;
  - 2 bpp: four a byte, the left one in bits 6-7;
  - 1 bpp: eight a byte, the left one in bit 7.
- A pixel's value is a palette entry: at 8 bpp any of 256; at fewer bits
  0 to 2^bpp - 1, which VERA adds to the sprite's or tile's palette
  offset (16 x the palette row).
- Sizes: sprites 8, 16, 32 or 64 pixels each way at 4 or 8 bits a
  pixel (VERA's sprites); tiles 8 or 16 pixels each way at 1, 2, 4 or
  8 bits a pixel.
- The number of frames is the file's size divided by one frame's bytes.

A 16 x 16 sprite at 4 bpp is 128 bytes a frame; an 8 x 8 tile at 4 bpp
is 32 bytes.

The file has no header, so the format (size and bits a pixel) is not in
it. Pixel Editor keeps it beside the file (a sprite's in `name.ani`, a
tile set's in `name.mhd`); for a file without them, choose the format in
the Image menu before opening it.

### The optional 2-byte header

With **View > 2-byte file header** on, every file Pixel Editor saves
(data, palette, map and attributes) starts with two bytes of 0, like a PRG file's
load address. X16 BASIC's `VLOAD` skips the first two bytes of a file,
`BVLOAD` loads every byte: use the header with `VLOAD`, none with
`BVLOAD`. When opening, a file whose size is two more than whole frames
(or 514 / 34 for a palette) is read without its first two bytes.

## Palette: `.pal`

VERA's palette as VERA holds it: 256 entries of 2 bytes, 512 bytes.

- Byte 0: green in bits 4-7, blue in bits 0-3.
- Byte 1: red in bits 0-3 (bits 4-7 are 0).

Copied to VRAM `$1FA00` it is the X16's palette. Saved as `name.pal`
beside `name.spr` or `name.til` (File > Save), or alone (File > Save
palette). Opening a `.pal` of 32 bytes (one row of 16 entries) puts it in
the palette row shown.

## Tile map: `.map`, `.att`, `.mhd`, `.mtl`

A tile set's map is saved beside `name.til` in up to four files. The map
is 32, 64, 128 or 256 cells across and down (View > Map width, Map
height), the sizes VERA's layers have.

### `.map`: the cells

VERA's tile map exactly: 2 bytes a cell, row by row, the top row first,
`width x height x 2` bytes (a 128 x 128 map is 32,768 bytes). Copied to
VRAM at a layer's map base, with the layer's map size set to the same
width and height, VERA shows it.

- Byte 0: the tile's number, bits 0-7.
- Byte 1:
  - bits 0-1: the tile's number, bits 8-9 (Pixel Editor's tile sets
    have fewer than 256 tiles, so these are 0);
  - bit 2: the tile flipped across;
  - bit 3: the tile flipped down;
  - bits 4-7: the palette offset. VERA adds 16 x the offset to the
    tile's colours 1-15; colour 0 stays 0 (see-through).

### `.att`: the attributes

One byte a cell, in the same order as `.map` (`width x height` bytes):
what the cell is to a game, not how it looks. Pixel Editor gives these
values names and colours; the numbers are what a program reads:

| Value | Name   | Try it                                   |
| ----- | ------ | ---------------------------------------- |
| 0     | empty  | nothing                                  |
| 1     | solid  | the sprite's hitbox cannot enter it      |
| 2     | ladder | climbed with Up and Down, no gravity     |
| 3     | hurt   | the sprite goes back to where it started |
| 4     | water  | the sprite falls slowly                  |
| 5-15  | yours  | nothing (named with View > Name this value) |

### `.mhd`: the map's size and names

A short text file (lines end with a line feed; `#` starts a comment):

```
# Pixel Editor's tile map (docs/PIXELFMT.md): .map VERA's entries, .att a byte a cell
map 128 128
tiles 8 8 4
attribute 0 empty
attribute 1 solid
attribute 2 ladder
attribute 3 hurt
attribute 4 water
```

- `map <width> <height>`: the map's size in cells.
- `tiles <width> <height> <bits a pixel>`: the tile set's format, so
  that `name.til` opens without choosing it in the Image menu first.
  A fourth number, if there, is the palette row the tiles open on;
  Pixel Editor writes none, and tiles open on row 0.
- `attribute <value> <name>`: a value's name (11 letters at most).

### `.mtl`: metatiles

Written only when the map has metatiles: blocks of 2 x 2 cells kept
with K, to paint with again. 8 bytes each (up to 32), the four cells'
`.map` entries in the order top left, top right, bottom left, bottom
right.

### Maps from before

Pixel Editor 1.0.7 saved only a 64 x 64 pixel preview (8 x 8 entries for
8 x 8 tiles, 4 x 4 for 16 x 16) and no `.mhd`. Such a `.map` still
opens: its entries go into the top left corner of a 32 x 32 map. A
`.map` without a `.mhd` of any other size opens as a square map of
that many cells.

With View > 2-byte file header on, `.map` and `.att` start with two
bytes of 0 as the other files do; opening skips them.

## Animations and hitbox: `.ani`

Saved beside `name.spr` (File > Save) as text:

```
# Pixel Editor's animations (docs/PIXELFMT.md)
sprite 16 16 4 0
hitbox 3 2 10 12
anim walk 0 3 8 loop
anim idle 4 4 8 loop
anim jump 5 7 12 once
```

- `sprite <width> <height> <bits a pixel> <palette row>`: the sprite's
  format, so that `name.spr` opens without choosing it first.
- `hitbox <x> <y> <width> <height>`: the part of the frame that
  collides, in the frame's pixels (no line: the whole frame).
- `anim <name> <first> <last> <fps> <how>`: up to 8 animations; frames
  `first` to `last` (counted from 0), `fps` frames a second (1-60),
  `how` one of `loop` (first to last, again), `ping-pong` (first to
  last and back) or `once` (first to last, then stays on last). Names
  are up to 8 letters; spaces become `_`.

## Exports

### C (cc65): File > Export as C

```c
/* ship: 2 frame(s) of 16 x 16, 4 bpp (VERA sprite data), from Pixel Editor */
const unsigned char ship[256] = {
    0x70, 0x00, ...
};

/* the palette: 16 entries of VERA's 2 bytes (GB, 0R), row 0 (VRAM $1FA00 + 0) */
const unsigned char ship_pal[32] = {
    ...
};
```

The name comes from the file's name (`ship.c`: `ship`; small letters,
digits and `_`). The data
are the `.spr` / `.til` bytes; the palette is the 16 entries of the row
shown (all 256 at 8 bpp), the `.pal` bytes.

### BASIC: File > Export as BASIC

```
10 REM SHIP: 2 FRAME(S) OF 16 X 16, 4 BPP, FROM PIXEL EDITOR
20 REM 256 BYTES OF VERA DATA FROM LINE 1000, THEN 32 OF PALETTE
1000 DATA 112,0,0,0,0,0,0,0,7,0,0,0,0,0,0,0
1010 DATA ...
```

Text with line numbers and line feeds, the form VeraBASIC loads. The
DATA lines (16 numbers a line, from line 1000 in steps of 10) hold the
data bytes, then the palette's bytes, the same bytes as the C export. A
program can `READ` them and `VPOKE` them into VRAM.

### The map and the animations in the exports

A tile set's export goes on after the palette with its map:

```c
enum { world_map_w = 128, world_map_h = 128 };

/* the map: VERA's tile map, 2 bytes a cell (...), row by row */
const unsigned char world_map[32768] = { ... };

/* the attributes: a byte a cell, the map's order (0 empty, 1 solid, 2 ladder, 3 hurt, 4 water) */
const unsigned char world_att[16384] = { ... };

/* the metatiles: 4 cells of 2 bytes each (top left, top right, bottom left, bottom right) */
const unsigned char world_meta[8] = { ... };
```

`_meta` only when there are metatiles. A sprite's export goes on with
its hitbox (when it has one) and animations (when it has some):

```c
/* the hitbox: x, y, width, height in the frame's pixels */
const unsigned char hero_hitbox[4] = { 0x03, 0x02, 0x0A, 0x0C, };

/* the animations, 4 bytes each: the first frame, the last, frames a second, how
   (0 loop, 1 ping-pong, 2 once) */
const unsigned char hero_anim[8] = {
    /* in this order: walk idle */
    0x00, 0x01, 0x08, 0x01, 0x00, 0x00, 0x08, 0x00,
};
```

The BASIC export puts the same bytes in its DATA lines after the
palette's, in the same order, and says so in REM lines from line 30:

```
30 REM THEN THE MAP: 128 X 128 CELLS OF 2 BYTES, ROW BY ROW
40 REM THEN ITS ATTRIBUTES, A BYTE A CELL
50 REM THEN 1 METATILE(S) OF 8 BYTES
```

or, for a sprite, `REM THEN THE HITBOX: X, Y, W, H` and `REM THEN 2
ANIMATION(S): FIRST, LAST, FPS, HOW (0 LOOP 1 PING-PONG 2 ONCE): WALK
IDLE`. When steps of 10 would take the DATA lines past line 63999 (maps
of 256 x 128 and more), they go in steps of 1.

## Try it (F5)

Try it shows a tile set's map on VERA's layer 0 and a sprite as VERA's
sprite 4: the one in the editor from memory, the other from its files
(the last of its kind saved or opened; asked for when there is none).
Its VRAM: the tiles at `$02800`, the map after them (on a 512-byte
step), the sprite's frames after the map (on a 32-byte step), all
below `$15400`; a map too big to fit there is refused. The palette: the
tile set's 256 entries; a 4 bpp sprite's palette row from its own
`.pal`. Everything is put back after Esc.
