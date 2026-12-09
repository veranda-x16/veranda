# Preferences

Preferences is Veranda's control panel. It is a desk accessory, so it
opens over any program.

## How to open it

- In the desktop: **Options > Preferences...** or **Veranda > Programs >
  Preferences**.
- In some programs: the first menu, **Desk accessory...**.
- Double-click **Preferences** in `/VERANDA/APPS`.
- Click the **date and time** in the menu bar: Preferences opens at the
  Date and Time rows.
- Click the **speaker** in the menu bar: only the volume slider opens.

Preferences has five pages: **Settings**, **Screen saver**, **Theme**,
**Desktop** and **Dock**.
The buttons at the bottom switch between them; the Screen saver page
opens from the first row of the Settings page. **Save** keeps your
changes. **Close** without Save leaves everything as it was.

## The Settings page

Each row has **<** and **>** buttons to change it.

| Row | Choices |
|---|---|
| Screen saver after | never, 1, 2, 5, 10, 15, 30 minutes, 1 hour: the screen saver starts when you do nothing for that long. The button next to it shows which saver is chosen and opens the **Screen saver** page. |
| Paper | the background colour of windows and pages: White, Cream, Mint, Sky, Silver, Sand |
| Ink | the colour of text and lines: Slate, Black, Navy, Brown, Forest, Plum |
| Sounds | **On** or **Off**; the volume, 0 to 63; **Menu ticks** (a small click when you choose a menu item) or **No menu ticks**; **Robot**: green for the Robot sound scheme (see below), plain for the standard sounds |
| Pointer speed | Normal, Fast, Faster |
| Video mode, switching | the video mode at start: 640 x 480, 640 x 240, 320 x 240, or "as it is"; and where Alt+Tab puts a program aside: **Programs aside: card** (Roomy: in RAM when it fits, else on the SD card, so programs may use nearly all the memory; the default below 2 MB) or **Programs aside: RAM** (Fast: always in RAM, so Veranda keeps memory free; the default with 2 MB) |
| Desktop, at power on | the desktop program Veranda starts (Veranda's shell is the normal one); and the button beside it: what starts when you switch the X16 on, **Veranda** or **BASIC** (see below) |
| Time zone | your distance from UTC: see [Date, time and time zone](Date-and-time.md) |
| Date, Time | the clock: see [Date, time and time zone](Date-and-time.md) |

The screen saver, the sounds and the pointer speed change at once when
you save. The paper, the ink and the video mode apply from the next program
that starts.

Veranda keeps the settings in `/VERANDA/.SYSTEM/Veranda Prefs` and reads
them every time it starts.

### Start Veranda when the X16 is switched on

The button on the **Desktop, at power on** row says what the X16
starts when you switch it on. Click it to change it, click **Save**,
then close Preferences: the desktop does the rest.

- **Veranda**: the desktop puts a small `AUTOBOOT.X16` in the **top
  folder** of the SD card. The X16 runs that file when it starts; it
  goes to `/VERANDA` and starts Veranda from there. Veranda Update keeps
  Veranda itself up to date and leaves this file alone.
- **BASIC**: the desktop removes that file, and the X16 starts in BASIC
  as it comes. A box tells you how to start Veranda from BASIC:

      DOS"CD:/VERANDA"
      BOOT

- **Another program**: the card's top folder has an `AUTOBOOT.X16` of
  another program. Veranda never writes over it on its own: if you
  choose **Veranda**, the desktop asks first. **Yes** keeps the other
  program's file as `AUTOBOOT.OLD` in the top folder; choosing **BASIC**
  later puts it back as `AUTOBOOT.X16`. **No** leaves it as it is.

![Preferences' At power on button](img/prefs-power-on.png)

### The volume slider

Click the speaker in the menu bar. A small box opens under it: drag or
click the **Volume** slider (0 to 63), or use the mouse wheel or the
arrow keys. **Mute** turns all system sounds off. Every change plays a
short sound. Click outside the box, or press Esc or Return, to close it.
The speaker in the menu bar is crossed out when the sounds are muted.

![The volume slider](img/volume.png)

## The Screen saver page

| Row | Choices |
|---|---|
| Screen saver | **Blank screen**: the screen goes dark (the video signal is turned off, so the monitor can sleep). **Pipes**: shaded pipes grow across the screen, turning and crossing, in the Sunroom colours, and start again when the screen is full. **Stars**: stars drift slowly across a night sky. **Clock**: the time in large digits moves slowly about the screen, the colon blinking every second. **Preview** shows the chosen saver straight away. |
| Start it after | as **Screen saver after** on the Settings page |
| Then the screen off | never, or after 1, 2, 5, 10, 15, 30 minutes or 1 hour of the saver: the video signal is turned off as with Blank screen, so the monitor can still go to power save |

Move the mouse or press a key to bring the screen back. That first key
or click goes no further: it does not reach the program.

The program you were using keeps running under the saver: music goes
on playing, downloads go on, and the screen comes back exactly as the
program left it. The saver draws only with VERA's sprites and gives
back the screen, the colours and the sprites it borrowed.

A program that must stay on the screen, such as VIDKIT Player playing a
video, keeps the saver away while it plays.

## The Theme page

The theme sets the colours of Veranda's own programs.

| Row | What it does |
|---|---|
| Theme | a ready set of colours: **Sunroom** (the default), Classic, Graphite, Mint, Veranda. It shows **Custom** when you change a colour. |
| Accent (title bars) | the colour of title bars |
| Desktop | the colour behind the windows |
| Highlight | the colour of selections and of an open menu |
| Mode | **Light** or **Dark** |

The colours you can choose: None, Sky, Blue, Azure, Cyan, Green, Yellow,
Orange, Rose, Lilac, Dusk, Chrome, Mist, Sage. A small preview shows a
desktop in your colours.

- **Sunroom** has mist-white title bars, a sage-green desktop and
  sky-blue selections.
- **Classic** has no colours: black and white, as GEOS had.
- **Dark** mode swaps the whole palette at once: light text on dark
  windows.

![The Theme page](img/prefs-theme.png)

![The desktop in dark mode](img/desktop-dark.png)

## The Desktop page

This page sets what is behind the windows.

| Row | What it does |
|---|---|
| Background | **Picture**, **Plain colour** (the theme's desktop colour: the default) or **Pattern** (one of eight GEOS patterns) |
| Picture | **Choose** opens the pictures in `/VERANDA/WALLPAPERS`: **Dusk**, **Still Water**, **Low Hills** and **Sunroom Tiles** |
| Pattern | the pattern's number |
| Colour | the colour |

In dark mode a picture shows its dark version by itself: Still Water
and Low Hills turn to night, with the moon in place of the sun. The
icons keep their colours on a picture: the desktop's own icons sit on
small white plates.

![The four pictures: Dusk, Still Water, Low Hills and Sunroom Tiles](img/wallpapers.png)

![The desktop on Still Water](img/desktop-still-water.png)

![The desktop on Dusk](img/desktop-dusk.png)

All four pictures are made of few, large shapes, so they leave room for
every program's colour icon.

If the chosen picture is no longer in `/VERANDA/WALLPAPERS` (for
example **Meadow**, which earlier versions had), the desktop shows the
plain colour instead. Your setting is kept; choose another picture in
Preferences to change it.

You can turn your own picture into a desktop picture with the SDK's
`tools/mkwall.py` on a PC, and copy the file into
`/VERANDA/WALLPAPERS`. See [For developers](For-developers.md). A
picture made with an older `mkwall.py` shows the icons as plain tiles:
make it again to get the colour icons.

The desktop takes the new background when Preferences closes. The
setting is kept in `/VERANDA/.SYSTEM/WALLPAPER.CFG`.

## The Dock page

This page lists the programs pinned to the desktop's **dock**, in their
order, up to 10. Click one to select it.

| Button | What it does |
|---|---|
| Add... | lists the programs in `/VERANDA/APPS` and its folders; click one to add it at the end (click anywhere else to go back) |
| Remove | takes the selected program out of the dock (the program itself stays) |
| Move up, Move down | moves the selected program one place towards the start or the end of the dock |

**Save** keeps the list. The dock shows it when Preferences closes, and
after a restart. The list is kept in `/VERANDA/.SYSTEM/SHELL.DSK`, with
the desktop's windows. You can also arrange the dock by dragging its
icons: see [The desktop](The-desktop.md).

## System sounds

With sounds on, Veranda plays: a chime at start, a sound when a program
starts, when a desk accessory opens and closes, when a question box
opens, a beep for errors, the alarm, a crunch when the trash is
emptied, and (if you want them) menu ticks. They use two of the PSG's
voices.

### The Robot sound scheme

Click **Robot** on the Sounds row so that it turns green, then Save, for a second set of sounds in the voice of a retro robot or an old
computer: blips, chirps and warbles instead of chimes. It is off until
you turn it on, so nothing changes for you unless you choose it.

The Robot scheme has a sound for each of these:

| When | Sound |
|---|---|
| Veranda starts | a boot-up: quick blips, a sweep up and a shimmering note |
| Shut down, BASIC, Quit Veranda | a power-down whine, falling |
| A program starts | three chirps up |
| A program ends and the desktop comes back | three chirps down |
| A program is put aside (Alt+Tab) | a zip down and a tap |
| A desk accessory opens, closes | two blips up, two blips down |
| A question box (Yes, No) | "bee-boo-bee?", the last note rising |
| A message box (OK) | two beeps with a metallic buzz |
| An error (the beep) | a low buzz that says no |
| The trash is emptied | a compactor: bursts of noise over a thud |
| Long work is done (a song opened or saved in Veranda Composer) | three rising blips and a shimmer |
| A menu item is chosen (with **Menu ticks**) | a short click |

The volume and **Off** work the same for both schemes, and the alarm
sounds the same. While a program plays music or sound of its own (MIDI
Player, Veranda Radio, Veranda Composer while a song plays, MOD Player
and other programs that play samples), the Robot sounds stay quiet so
they never get in its way.
