# Installing Veranda

## What you need

- A Commander X16 with at least **512 KB** of banked RAM (a stock
  machine). 2 MB gives more room for programs and documents.
- The X16's SD card, formatted FAT32 (as it comes).
- A mouse. Most of Veranda needs one.
- The **Veranda package**: a folder with `VERANDA`, `DOCUMENTS` and `PC`
  in it: the SD-card zip of a release (`veranda-<version>-sdcard.zip`),
  or one you build from the source with `tools/mkdist.sh` (see
  [For developers](For-developers.md)).
- For the network programs: TexElec's Serial & ESP32 Network Card. See
  [Network setup](Network-setup.md).

## Copy the package to the SD card

Put the SD card in your PC. Copy the package's folders to the **top
level** of the card:

| Folder | What is in it |
|---|---|
| `/VERANDA` | the system: `VERANDA.PRG`, `AUTOBOOT.X16` (the same program, for `BOOT`), `VERANDA.SYS`, `RBOOT`, `SHELL.cvt` (the desktop), Veranda Setup, `RESCUE` (see [Veranda Update](Veranda-Update.md#if-veranda-does-not-start-after-an-update)), `README.txt`, `UPDATE.LST`, `SHOP.LST` (the list of the optional programs) |
| `/VERANDA/APPS` | the programs, in a folder for each kind (see [Files and folders](Files-and-folders.md#the-programs-folders)) |
| `/VERANDA/FONTS` | the fonts: Gate Sans, Gate Mono 10 and 12 |
| `/VERANDA/WALLPAPERS` | desktop pictures: Dusk, Still Water, Low Hills and Sunroom Tiles |
| `/VERANDA/DICT` | Veranda Write's spelling code; its dictionaries go here too when you get them (Tools > Get dictionaries) |
| `/VERANDA/TEMPLATES` | Veranda Write's templates, English (`EN`) and Polish (`PL`) |
| `/VERANDA/HELP` | VeraBASIC's help, this manual in text form, the VeraBASIC reference card (PDF) |
| `/DOCUMENTS` | your files. The desktop opens here and programs save here. VeraBASIC and Veranda Composer put their examples here when you install them. |
| `/PC` | small Python programs that run **on a PC**, not on the X16: Veranda Update's PC source; Veranda Claude, Ask and Gemini bring their helpers here |

## The optional programs

A release's package has the desktop and the everyday programs. The
bigger and more specialised ones are **optional**: the games, the music
and video players and Veranda Composer, Veranda Chat, Claude, Ask,
Gemini and Gopher, and VeraBASIC. Install the ones you want with
[Veranda Shop](Shop.md) (in `/VERANDA/APPS`), over the Wi-Fi modem.
Without the modem, copy the folders of the release's
`veranda-<version>-shop-programs.zip` to the card's top as well: it has
all of them.

A card that already has them (a card from before the Shop) keeps them:
Veranda Update never deletes a program, and it brings the optional
programs the card has up to date with the rest.

## Veranda's own folder

Veranda makes one more folder by itself: `/VERANDA/.SYSTEM`. It is
hidden. It keeps your settings, alarms, the clipboard, the Note File,
the trash, saved servers and bookmarks.

Your own files and folders on the card stay where they are.

## Start Veranda

Put the card back in the X16 and turn it on. At the `READY.` prompt
type:

    DOS"CD:VERANDA"
    BOOT

`BOOT` runs `AUTOBOOT.X16` in that folder. You can also type
`LOAD"VERANDA.PRG"` and then `RUN`.

To have Veranda start by itself every time you switch the X16 on, set
**At power on** to **Veranda** in [Preferences](Preferences.md#start-veranda-when-the-x16-is-switched-on).
To turn the computer off, use **Veranda > Shut down...** on the desktop
(see [The desktop](The-desktop.md#shut-down)).

While it starts, Veranda shows a calm sage-green screen with the word
"Veranda" and a thin bar under it that fills as the system, the desktop
and its icons are read from the card. When the bar is full the desktop
appears at once, Veranda plays a short sound, and a window shows
`/DOCUMENTS`. The same screen shows after **Restart** and when you go
back to Veranda from BASIC.

If the screen goes back to BASIC with `VERANDA.SYS NOT FOUND`, the card
has no `VERANDA.SYS` in the folder you started from; with `NOT OF ONE
BUILD`, see [Veranda Update](Veranda-Update.md#if-veranda-does-not-start-after-an-update).

## The first start

- On the first start, the desktop runs **Veranda Setup** once. On a new
  card it only writes a log. On a card with an older Veranda it moves
  the files into the new folders (see below).
- If the X16's clock was never set, the menu bar shows **Set clock** at
  the right. Click it and set the date and time: see
  [Date, time and time zone](Date-and-time.md).
- The default look is **Sunroom**: mist-white title bars, a sage-green
  desktop and sky-blue selections. You can change it in
  [Preferences](Preferences.md).

![The desktop after the first start](img/desktop-icons.png)

(In the emulator the card's icon at the top right says "Host folder".
On a real X16 it shows the card's name.)

## A card with an older Veranda

Older Veranda builds kept everything in `/VERANDA`. To update such a
card:

1. Copy the package's `VERANDA` folder over the card's `VERANDA`
   folder (replace the files).
2. Copy the package's `DOCUMENTS` folder to the top of the card.
3. Start Veranda. Veranda Setup runs once:
   - settings, the Note File, scraps and the trash go to
     `/VERANDA/.SYSTEM`;
   - programs go to `/VERANDA/APPS` (an old copy of a program that is
     already there goes to `/VERANDA/.SYSTEM/OLD`);
   - fonts go to `/VERANDA/FONTS`;
   - your documents (`.cvt` documents, `.TXT`, `.BMP`, `.MOD` ...) go
     to `/DOCUMENTS`. If a name is taken there, the file gets `~2`.

Programs (`.PRG`) and your own folders stay where they are. **Nothing
is deleted.** The list of what moved where is in
`/VERANDA/.SYSTEM/LAYOUT.LOG`.

A card with all its programs right in `/VERANDA/APPS` (before 1.0.6):
see [Files and folders](Files-and-folders.md#the-programs-folders).

To update a card that already has the new folders, you can also use
[Veranda Update](Veranda-Update.md).

## Next

- [The desktop](The-desktop.md)
- [Your first letter](Your-first-letter.md)
