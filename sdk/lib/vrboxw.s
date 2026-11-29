; Veranda SDK: vr_box_width (vr.h; DECISIONS V240), the width the next
; box (vr_alert, sysui's ui_message, ui_confirm, ui_ask) takes: cards, 0
; from its texts; the box sets it back to 0. A byte of its own object, so
; a program that never sets it links only that byte.
.export _vr_box_width
.segment "BSS"
_vr_box_width:	.res 1
