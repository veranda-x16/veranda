# Veranda Radio

Veranda Radio plays stations of music from the web on the X16's own
chips, the YM2151 and VERA's sound generator (PSG), one song at a time:

- **Chip music**: VGM and VGZ files and [vgmrips.net](https://vgmrips.net)'s
  ZIP packs, arcade and computer songs for the YM2151 and the SN76489.
  The Wi-Fi card's ESP32 makes them into the X16's register writes; this
  needs the optional **Veranda Zimodem** firmware on the card (below).
- **ZSM**, the X16's own music, and **MIDI files** (played by MooingLemur's
  Melodius, MIDI Player's engine): these work with the usual Zimodem too.

Version 1.0, MIT licence. In `/VERANDA/APPS/Music and Video` as `Veranda Radio.cvt`.

![Veranda Radio playing a track of a pack](img/radio.png)

## The window

The toolbar: Previous, Play/Pause, Stop, Next, **Shuffle**, the volume
(0-10). The **stations** at the left: double-click one (or Return) to
tune in; at a song's end the next plays. **Now playing**: the title,
game, system and composer, the track of a pack, the time, the chips
("retuned": a 4 MHz chip's notes moved to the X16's), the buffer. Below,
a meter for each voice. The status bar says what Radio does and which
firmware the card has.

Keys: Space play/pause, Esc stop, Right/Left next/previous, + and -
volume, S shuffle, Up/Down a station, Return tune in, Ctrl+Q quit.
Stations > Read the stations again after you edit them.

## The stations

Radio reads `/DOCUMENTS/STATIONS.TXT` when it is there, else
`/VERANDA/STATIONS.TXT` (the ones it comes with). Copy that file to
`/DOCUMENTS` and edit it:

    [My station]
    https://vgmrips.net/files/Arcade/Capcom/Forgotten_Worlds_%28CP_System%29.zip
    https://example.org/song.vgz
    https://example.org/tune.zsm
    https://example.org/piece.mid
    /MUSIC/MYSONG.ZSM

`[Name]` begins a station, then a song a line (an address, or a file on
the card): `.vgm`, `.vgz`, `.zip` (a pack: all its tracks) chip music;
`.zsm`; `.mid`. `list <address>` reads the songs from a text file on the
web. Lines starting `#` are notes. `.mod` modules come later.

Its stations: Capcom CP System, Sega System 16, Sharp X68000 and Tandy
1000 packs from vgmrips.net; ZSMKit's demo songs (MooingLemur, MIT, on
GitHub); classical MIDI from [The Mutopia Project](https://www.mutopiaproject.org)
(Creative Commons). The music stays on those sites and belongs to its
composers and publishers (the packs are their rippers' work): Radio
fetches a track only when it plays it, from a pack only its directory
and that track, never the whole pack.

## The firmware: Veranda Zimodem

Chip music needs Veranda Zimodem on the card (TexElec's Serial & ESP32
Network Card): Zimodem with `AT+VCHIP` (and Veranda Web's `AT+VPIC`)
added. Without it a chip-music station says "Veranda Radio needs the
optional Veranda Zimodem firmware", once; MIDI, ZSM and the card's files
still play. The file (`veranda-zimodem-4.0.3-vpic1.1-vchip1.0.bin`), how
to save the card's own first, flash it over USB and go back are in the
`veranda-zimodem` repository's `FLASHING.md`.

## Good to know

- The music goes on while a menu is open; a box (About) and Alt+Tab
  pause it until it closes or you come back.
- Chips the X16 lacks (YM2612, samples, a second YM2151) are left out;
  a 4 MHz song's vibrato is a little slower.
- A song plays through and its loop once more. Files: MIDI up to 256 KB,
  chip music up to 112 KB.
- System sounds use PSG voices 14 and 15.
- Song tags and file names with Polish letters (and the rest of
  Veranda's characters) show in the Gate Sans font from
  `/VERANDA/FONTS`; a letter Veranda lacks shows without its accent.
