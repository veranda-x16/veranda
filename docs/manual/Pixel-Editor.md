# Pixel Editor

Pixel Editor draws the small pictures that programs need: a program's
colour icon and small icon, its black and white GEOS icon, VERA sprites
with several frames and named animations, tile sets and the tile maps
made of them, with a collision layer for games. It saves them in plain files that
C and BASIC programs can load (see the formats in `docs/PIXELFMT.md` of
the source), and it can put new icons straight into a program's `.cvt`.

While Pixel Editor runs, the screen is in the 320 x 240 mode.

![Pixel Editor with a sprite](img/pixel.png)

## Start it

- Double-click **Pixel Editor** in `/VERANDA/APPS/Programming`.
- Double-click a `.spr` or `.til` file: Pixel Editor opens it.

Pixel Editor needs 20 free RAM banks. Close other programs first if it
says there are not enough. With 512 KB of RAM a tile map can be up to
128 x 128 cells (or 256 x 64); with 2 MB, up to 256 x 256.

## The screen

- **The menu bar**: Pixel Editor, File, Edit, Image, Frame and View.
- **The tools** on the left: **pencil** (P), **eraser** (E), **line**
  (L), **rectangle** (R), **filled rectangle** (B), **fill** (F) and the
  **eyedropper** (I), which takes the colour of the pixel you click.
  Under them, the colour you draw with.
- **The picture**, large, in the middle. Each square is one pixel. A
  checker pattern shows colour 0 when it is see-through.
- **The preview** at the top right, at its real size.
- **The palette** under the preview: click a colour to draw with it.
  `[` and `]` choose the colour before and after.
- **The colour's levels** (sprites and tiles): three rows of 16 cells,
  red, green and blue. Click a cell to set that level of the colour.
- **The status lines** at the bottom: the file's name (a `*` means
  changes not saved), what is being drawn, the pixel under the pointer,
  the colour and the zoom.

## Drawing

Choose a tool and a colour, then click or drag in the picture. Lines and
rectangles show an outline while you drag and are drawn when you let go.
Fill colours the area of one colour you click, up to its edges.

- **Edit > Undo** (Ctrl+Z) and **Redo** (Ctrl+Y) go back and forth
  through the last changes: up to 16, fewer for large frames.
- **Edit > Copy frame** (Ctrl+C) and **Paste frame** (Ctrl+V) copy a
  whole frame; **Clear frame** empties it.
- **Flip across** (H), **Flip down** (V), **Rotate right** (T, square
  frames) and **Shift** left, right, up or down (the pixel that leaves one
  side comes back at the other).
- **View > Zoom in** (+) and **Zoom out** (-); the arrow keys move the
  view when the picture is larger than the screen.
- **View > Grid** (G) shows or hides the lines between pixels.
- **View > Colour 0 see-through** shows colour 0 as a checker or as its
  colour.

## Icons

**File > New icon** starts a set of three:

- the **colour icon**, 32 x 32 (the icon in the desktop's icon view),
- the **small icon**, 16 x 16 (the list and the small icons view),
- the **GEOS icon**, 24 x 21, black and white.

PgDn (or Tab) and PgUp go from one to the next; the preview shows all
three. The colours are the icons' palette: see-through, the ink (K),
and the 15 colours of Veranda's icons.

**Edit > Small icon from large** makes the small icon from the colour
icon, the same way `vpack.py` does for a program without one. Touch it
up afterwards.

**File > Save** writes the colour icon as `icon.txt`, the small icon as
`small.txt` and, when you drew one, the GEOS icon as `icon.pbm`: the
files a program's `app.hdr` names (`icon3 = icon.txt`,
`icon16 = small.txt`, `icon = icon.pbm`). Another name, such as
`rocket.txt`, saves `rocket-small.txt` and `rocket.pbm` beside it.

**File > Icons to a program** puts the icons into a program you choose
(a `.cvt`): its colour and small icons are replaced, and its GEOS icon
too when you drew one. The program itself is not changed. **File >
Icons from a program** loads a program's icons to edit them.

## Sprites

**File > New sprite** starts a sprite of one frame. The **Image** menu
sets its width and height (8, 16, 32 or 64 pixels) and its colours: 16
(4 bits a pixel) or 256 (8 bits). The frames you have are changed to the
new size.

The **Frame** menu:

- **Next** (PgDn) and **Previous** (PgUp) go through the frames.
- **Insert new** adds an empty frame after this one, **Duplicate** a
  copy of it; **Delete** removes it.
- **Play or stop** (Space) shows the frames one after another in the
  preview; **Faster** and **Slower** change the speed.
- **Onion skin** (O) shows the frame before this one faintly under it;
  press O again to show the next one too, and again to turn it off.

With 16 colours the sprite uses one row of 16 colours of the palette:
**View > Palette row up** and **down** (or the `-` and `+` boxes under
the palette) choose the row. The first colour of a row is see-through
for VERA's sprites.

### Animations and the hitbox

A sprite can have up to 8 named animations, such as "walk" for frames 0
to 3 and "idle" for frame 4:

1. Go to the first frame of the animation and choose **Frame > New
   animation...**. Type its name (walk, idle and jump are offered).
2. Go to its last frame and choose **Frame > Animation ends here**
   (**Animation starts here** moves the start).
3. **Frame > Play it** chooses how it plays: loop, ping-pong (forwards
   and back) or once. **Faster** and **Slower** set its frames a
   second.

**Frame > Animation** (N) chooses which animation Space plays; "all
frames" plays every frame. **Edit > Delete animation** removes the one
chosen.

The **hitbox** is the part of the sprite that bumps into things in a
game. Choose **Image > Draw the hitbox** and drag a rectangle over the
frame; it is shown as a dashed outline. **Image > No hitbox** removes
it.

The animations and the hitbox are saved beside the sprite in a `.ani`
file, which also keeps the sprite's size and colours.

## Tiles

**File > New tiles** starts a set of four tiles of 8 x 8. Tiles can be 8
or 16 pixels wide and high, with 2, 4, 16 or 256 colours (1, 2, 4 or 8
bits a pixel). Next and Previous go through the tiles; Insert new and
Duplicate add more.

The preview shows the top left corner of the map. Click a place in it
to put the tile you are drawing there, to see how the tiles fit
together.

## The tile map

**View > Edit the map** (M) shows the map in the large area instead of
one tile; M again goes back to the tile. The map is 32, 64, 128 or 256
cells across and down: **View > Map width** and **Map height** step
through the sizes (what fits is kept).

- **The preview** becomes the tile set: click a tile to paint with it.
- **The tools** paint cells: the **pencil** paints the tile, the
  **eraser** empties cells, **line** and **filled rectangle** paint lines
  and blocks of it, **fill** paints the area of cells like the one you
  click, the **eyedropper** takes a cell's tile, flips and palette row.
- **H** and **V** flip the tile you paint with across and down;
  **Palette row up** and **down** choose its palette row. The status line
  shows them.
- **Selecting a block:** the **rectangle** tool selects (a dashed
  outline); **Ctrl+C** copies the block and **Ctrl+V** makes it what the
  pencil paints. Choosing a tile goes back to single tiles.
- **Metatiles:** copy a block of 2 x 2 cells and press **K** to keep it
  as a metatile; **U** takes the next metatile to paint with.
- **Moving around:** the arrow keys move half a screen, the scroll bars
  at the right and bottom jump, and **Shift** + drag moves the map with
  the pointer. **Zoom in** and **out** show the cells at 1x or 2x.

### Attributes (collision)

Each cell also has an attribute, a number a game reads to know what the
cell is: 0 empty, 1 solid, 2 ladder, 3 hurt, 4 water, and up to 15 of
your own. **View > Paint attributes** (A) makes the tools paint
attributes instead of tiles: the palette shows their colours, and the
cells show them as a dotted overlay. **View > Show attributes** turns
the overlay on and off; **View > Name this value...** names the
attribute chosen.

### Try it

**View > Try it** (F5) runs the map and a sprite the way a game would:
the map as a real VERA tile layer and the sprite as a real VERA sprite,
on the whole screen. It uses the tile set or sprite you are editing and
the last sprite or tile set you saved or opened (it asks for one when
there is none).

- The arrow keys or joystick 1 move the sprite. It plays its "walk"
  animation while it moves and "idle" while it stands.
- Solid cells stop its hitbox, ladders let it climb, hurt sends it back
  to the start and water slows its fall.
- **G** turns gravity on and off: with gravity, Up (or Space) jumps.
- **Esc** goes back to the editor, as it was.

## Saving and exporting

- **File > Save** (Ctrl+S) and **Save as** write a sprite as `.spr` and
  tiles as `.til`: the bytes VERA shows, frame after frame. The palette
  goes beside them as a `.pal` file (512 bytes). A sprite's animations
  and hitbox go in a `.ani` file; a tile set's map in a `.map` file
  (VERA's tile map), its attributes in a `.att` file, its size and the
  attributes' names in a `.mhd` file and its metatiles in a `.mtl`
  file.
- **View > 2-byte file header** adds two bytes at the start of each file
  saved, for BASIC's `VLOAD`.
- **File > Save palette** writes the palette alone.
- **File > Open** (Ctrl+O) opens a `.spr`, `.til`, `.pal`, `.map`,
  `icon.txt` or `.pbm` file. The size and colours come from the `.ani`
  or `.mhd` file beside it; for a file without one, choose them in the
  Image menu first. Maps saved by earlier versions open too.
- **File > Export as C** writes the frames and the palette as C arrays
  for cc65, then the map, its attributes and metatiles, or the sprite's
  hitbox and animations.
- **File > Export as BASIC** writes the same bytes as DATA lines from
  line 1000, ready for a BASIC program to `READ` and `VPOKE`.

When you start a new picture, open another or quit with changes not
saved, Pixel Editor asks whether to save them first.

## Keys

| Key | Does |
|---|---|
| P, E, L, R, B, F, I | pencil, eraser, line, rectangle, filled rectangle, fill, eyedropper |
| [ and ] | the colour before, after |
| + and - | zoom in, out |
| G | grid on or off |
| H, V, T | flip across, flip down, rotate right |
| PgDn, Tab, `.` | next frame, tile or icon |
| PgUp, `,` | previous |
| Space | play or stop the animation |
| O | onion skin: the frame before, both, off |
| N | the next animation |
| M | edit the map or the tile |
| A | paint attributes or tiles (the map) |
| K, U | keep a 2 x 2 block as a metatile, take the next one (the map) |
| F5 | Try it |
| arrow keys | move the view |
| Ctrl+O, Ctrl+S, Ctrl+Q | open, save, quit |
| Ctrl+Z, Ctrl+Y | undo, redo |
| Ctrl+C, Ctrl+V | copy, paste the frame |
