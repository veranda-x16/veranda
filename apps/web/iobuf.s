; Veranda Web (DECISIONS V342): inflate.s's output buffer is main.c's ln
; (256 bytes: INFL_IOBSZ), as Veranda Pictures' is (V323): while a page is
; inflated nothing else uses ln (lay.c and draw.c read rows into it from
; the main loop, not from the sink). MIT licence (see LICENSE).
.import _ln
.export _iobuf
_iobuf = _ln
