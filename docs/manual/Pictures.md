# Veranda Pictures

Veranda Pictures shows JPEG, PNG, GIF and BMP pictures on the X16's
320 x 240 screen, each in 236 colours of its own. It zooms in, shows a
picture's details, plays animated GIFs, keeps a strip of the folder's
pictures, saves a picture for Colour Paint and makes a desktop wallpaper
from it. Version 1.0.

![Veranda Pictures showing a photograph](img/pictures.png)

## Start it

- Double-click a picture (`.JPG`, `.JPEG`, `.PNG`, `.GIF`, `.BMP`) on the
  desktop.
- Double-click **Veranda Pictures** in `/VERANDA/APPS/Graphics`: the Open box
  appears.

The picture fills the screen as far as it can: a large one is made
smaller to fit, a small one is shown at its size, or twice its size when
that still fits. Around it is a dark grey theatre.

## The bars

A bar at the top shows the picture's name, its place in the folder
("3 of 12") and the size it is shown at. A bar at the bottom has the
buttons (previous, slideshow, next, zoom, info, wallpaper, folder) and a
line of messages. The bars hide after 3 seconds without a key or a mouse
move; **Tab** shows or hides them.

## Going through a folder

**Space** or **Right** shows the next picture of the folder, **Backspace**
or **Left** the one before (by name, and round again at the end). **P**
starts or stops a slideshow (a picture every 5 seconds). **O** or the
folder button opens another picture.

A picture that takes long to open (more than about three seconds) gets a
**quick copy**: the picture as shown, kept in a hidden `.PICS` folder
beside it. The next time it opens in a second or so, as long as the
picture's size and date have not changed. The quick copies are Colour
Paint pictures; deleting the `.PICS` folder removes them.

## Zoom

**Z** (or the zoom button) goes from the fitted view to 100 % (a
picture's pixel a screen pixel) and 200 %, and back. Zoomed, the
**arrow keys** move the window over the picture by half a screen, and a
small map at the bottom right shows where it is. **Space** and
**PgDn**, **PgUp** still go to the next and previous picture.

Each zoom or move opens the picture again for the part shown. A large
JPEG works out only the blocks of that part, but still reads the whole
file: on a big photograph that takes as long as opening it. A JPEG wider
than about 1,150 pixels cannot be shown at 100 % ("Too large to zoom
in"); its fitted view stays.

## Info

**I** (or the info button) shows a box with the picture's name, its kind
(for a JPEG baseline or progressive and its colour sampling; for a PNG
its colours and bits; for a GIF its frames), its size and the file's,
the size it is shown at and its colours, the time it took to open, and
for a photograph with EXIF the date it was taken and the camera. Any key
closes it.

## Animated GIFs

A GIF of more than one frame plays by itself after its first frame is
shown: **Return** stops it or plays it again, **.** (full stop) shows the
next frame. Frame delays, transparency and the three ways a frame is
cleared are followed; the animation loops until a key. When all frames
fit in memory they are kept after the first round and the next rounds
are quicker. A GIF larger than 640 pixels across, or with a screen of
more than 163,840 pixels, shows its first frame only ("Too large to play").

## Progressive JPEGs

A progressive JPEG is shown from its first scan, which holds each 8 x 8
block's average colour: an eighth of the picture's size. A phone
photograph of 2560 pixels across or more fills the screen this way; a
smaller one looks blocky. The message line says "Its first scan (1/8)".

## Filmstrip

**F** shows a strip of the folder's pictures over the bottom of the
picture: seven thumbnails, the one shown in the middle. **Left** and
**Right** move the frame, **Return** opens the picture framed, **F** or
**Esc** closes the strip. Thumbnails come from the quick copies when
there are any (quick), else from the pictures themselves (a few seconds
each); they appear one by one, and a key never waits for them.

## Save as a Veranda picture

**S** saves the picture as shown as a Colour Paint picture (320 x 240,
its own palette), in a folder of your choice, named after the picture.
Colour Paint opens it for painting.

## Use as wallpaper

**W** (or the wallpaper button) makes the picture the desktop's
wallpaper: a file in `/VERANDA/WALLPAPERS` named after the picture, and
the desktop's setting changed to it. The desktop shows it when you
return to it. The wallpaper is built from small two-colour halftone
tiles in up to 81 colours, so it looks like a fine print from a
distance; it takes about 15 seconds. `mkwall.py` in the SDK makes sharper ones
on a PC. Preferences
switches the wallpaper back.

## Dithering

**D** goes through the three ways a picture's colours are put on the
screen: error diffusion (the default), an ordered pattern, and none. A
picture whose colours all fit is never dithered.

## Keys

| Key | Action |
|---|---|
| Space, Right, PgDn | the next picture (zoomed: Right moves the window) |
| Backspace, Left, PgUp | the picture before (zoomed: Left moves the window) |
| Up, Down | zoomed: move the window |
| Z | zoom: fit, 100 %, 200 % |
| I | the info box |
| F | the filmstrip |
| Return, . | (an animated GIF) play or stop; the next frame |
| S, Ctrl+S | save as a Veranda picture |
| W | use as wallpaper |
| D | the dithering |
| P | the slideshow |
| Tab | the bars |
| O, Ctrl+O | open another picture |
| Esc | stop a picture opening; quit |
| Ctrl+Q | quit |

## Limits

- JPEG: baseline and extended (8-bit, Huffman), and progressive from
  their first scan; 4:2:0, 4:2:2, 4:4:4 and grey. Arithmetic coding,
  12-bit and CMYK pictures are not read.
- PNG: every colour type and bit depth, interlaced too; an APNG shows its
  first frame.
- GIF: 87a and 89a, interlaced, transparent, animated.
- BMP: 1, 4, 8, 16, 24 and 32 bits, RLE4 and RLE8.
- A large photograph takes time: a 1024 x 768 JPEG about 40 seconds, a
  phone photograph a few minutes. **Esc** stops it.
- A folder of up to 110 pictures.

## See also

- [Colour Paint](Colour-Paint.md): painting in colour; it opens the
  pictures Veranda Pictures saves.
- [View](View.md): text, Paint pictures and scraps.
- [Preferences](Preferences.md): the desktop's wallpaper.
