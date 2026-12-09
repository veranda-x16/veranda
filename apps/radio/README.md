# Veranda Radio

Stations of music from the web on the X16's own chips (DECISIONS
V430-V439; the manual: `docs/manual/Radio.md`):

- **chip music** (VGM, VGZ, vgmrips.net's ZIP packs; YM2151 and SN76489)
  through the Wi-Fi card's optional Veranda Zimodem firmware: its
  `AT+VCHIP` (veranda-zimodem's `VCHIP.md`) fetches the file, retimes the
  writes to VERA's frame (59.52 Hz), retunes a 4 MHz YM2151 to the X16's
  3.58 MHz, maps the SN76489 to the PSG, and sends ZSM's commands;
- **ZSM**: the firmware's stream, or fetched by the X16 (HTTP/1.0 through
  vrnet, https by the modem's ATCS) straight into the ring;
- **MIDI**: fetched whole into RAM banks and played by MooingLemur's
  Melodius (MIDI Player's copy in `apps/midiplay/vendor/melodius`,
  assembled from there: one source for both programs);
- files on the card (ZSM, MIDI).

## How it fits

- **Main RAM**: `main.c` (the start; everything that maps another RAM bank:
  the ring, the stations' text, MIDI files into banks; the doors into the
  overlays), `play.s` (the players, ticked by `intTopVector`), Melodius,
  `../sysui/sysui.c`, vrnet. The C stack is 1.5 KB (the test build's 1 KB).
- **Overlay 1** (appBank): `ui.c`, the window (MIDI Player's toolbar keys,
  signs and slider).
- **Overlay 2**: `net.c`, the stations and their songs, the firmware's
  stream, the card's files.
- **Overlay 3**: `http.c`, HTTP and the firmware's question.
- **Overlay 4** (test build only): `tests/radio_play.c`.
- **RAM banks**: the records, 2 for the ring (16 KB: a few seconds to
  minutes of music), 1 for the stations' text, 1 for a station's list,
  a MIDI file's own (up to 32).

## The players (play.s)

`eng_mode` chooses: `E_STREAM` (ZSM version 1's commands from the ring,
the YM2151 and the PSG written directly; a step of 8.8 ticks a frame for
a ZSM's own rate) or `E_MIDI` (Melodius). The main loop reads the socket
only when the ring has room, so the modem sends no faster than the music
plays. An underrun (the ring short of the next command) holds the music
for that frame and is counted.

**Stage 2 (MOD)** would be a third mode: the module fetched whole into
RAM banks as a MIDI file is (`K_MOD` entries are recognised already),
MOD Player's engine (x16-mod, `make veranda`) beside Melodius.

## Building

    make          Radio.cvt (against ../../build/sdk)
    make test     the test build (RD_TEST)

Gate: `tools/gate_radio.sh`.
