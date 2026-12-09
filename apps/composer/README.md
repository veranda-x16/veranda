# Veranda Composer

Music on the YM2151, the PSG and VERA PCM (DECISIONS V217: Stage 0, the spike;
V218: Stage 1; V219-V225: the approved redesign, samples, the BLAST GRID
songs; V226: regions; V229, V231-V233: drum repeats, flams, row lengths
and choke groups, the Mixer, templates, ZSM export; V234: recording from
the keyboard): eight tracks, a piano
roll and drums with velocity, Tone, Sounds, samples, a Mixer, songs of
regions as `.VCS` files, exported as ZSM. The plan is
`VERANDA_COMPOSER_PLAN.md`, the design `composer-design/` in the
distribution's folder; the manual `docs/manual/Veranda-Composer.md`.

## How it fits

- **Main RAM**: `main.c` (the start, the presets, the song's state, small
  calls into `cor.c`), `mdl.c` (each track's notes in a RAM bank),
  `eng.s` (the engine, the 60 Hz tick; `rec.inc` its recording keys: the
  ROM's key hook, the queues; their tick work in overlay 7's bank), `pcm.s` (the samples' mixer into
  VERA PCM), `ft.s` (the fast text), `ph.s` (the playhead), `grid.s` (a
  card row, a picture straight to VRAM), `../sysui/sysui.c` (lean).
- **Overlays** (a RAM bank each, so they are kept few and contiguous:
  V231): 1 `ui.c` (appBank: the menus, the control bar, the view bar, the
  keys and the pointer); 2 `roll.c` (the roll's grid); 3 `drums.c`; 4
  `tracks.c`; 5 `dlg.c` (the file dialog); 6 `file.c` (reading `.VCS`,
  the alerts); 7 `vel.c` (the roll's header and velocity lane), `rec.inc`'s
  tick part and `psg.inc`'s (the PSG's voices, V660); 8 `cor.c`
  and `mix.c` (the Mixer); 9, 10, 14 the pictures (`pics.s`, made by
  `mkpics.py`; 10 also `start.c`); 11 `tone.c` and `rec.c` (recording); 12 `snd.c` (Sounds); 13 `smp.c` (Samples);
  15 `drow.c` (the drum row panel, the lane, the steps' work); 16
  `fwrite.c` (writing `.VCS`), `imp.c` (WAV and ZCM import) and
  `recu.c` (a take's undo, the quantize button);
  17 `reg.c` (the regions' table and work); 18 `regd.c` (the regions drawn
  and dragged, the cycle band) and `zsm.c` (File > Export ZSM); 19 `mid.c`
  (File > Export MIDI and Import MIDI) and `init.c`.
- **RAM banks**: the records, 1 for the presets, 1 for the fonts, 8 for
  the tracks, 1 for a take's undo (at the first take); 9 for the samples when a song has one (V701: at 512 KB the longest run free, 8 in the emulator: 56 KB and the overviews;
  a new overlay must share a bank).
- The test build adds `tests/composer_play.c`, `tests/composer_test2.c`
  (with `composer_test3.c`) and `tests/composer_test5.c` (with
  `composer_test4.c`) as the three overlays after the program's;
  `ComposerM.cvt` packs the first alone (the gate's main session, V661).
- `songs/`: the demo songs (the music of BLAST GRID, `tools/bg2vcs.py`).

## Building

    make SDK=../../build/sdk          # Composer.cvt
    make test SDK=../../build/sdk     # the gate's test build
    python3 mkpics.py                 # pics.s, pics.h (after tools/kbuild.py)

The gate: `tools/gate_composer.sh` (R49, 512 KB; `SPIKE=1` adds Stage 0's
measurements in real time; the BLAST GRID check when its folder is there).

MIT licence (see LICENSE).
