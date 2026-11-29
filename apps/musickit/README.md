# Music kit

What Veranda's music programs share (DECISIONS V217): MIDI Player
(`apps/midiplay`) and Veranda Composer (`apps/composer`).

- `digits.h`: big digits (the Calculator's 0-9 and a colon), for a
  display of time or position, put up as one raw `WBitmapUp`.
- `notes.h`: the small letters of notes' names (C D E F G A B, a sharp,
  the digits, a minus), 7 rows, also put up as raw bitmaps: the kernel's
  text is far slower.
- `gmnames.h`: the 128 General MIDI programs' names, short, for an
  overlay's table.
- `mkkit.py` writes `digits.h` and `notes.h` (`python3 mkkit.py`).

MIT licence (see LICENSE).
