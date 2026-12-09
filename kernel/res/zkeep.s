; Veranda resident core: the kept desktop's three bytes (DECISIONS V561).
; In a file of their own, linked after the others (kbuild takes them by
; name), so that no other variable of the core moved for them.

.include "kernel.inc"

.export kDesk, kDkLo, kDkC

.segment "DATA"

; (V561) the desktop kept in free RAM banks (bank F's DkHit and DkKeep,
; bank W's BankAlloc): kDesk $80 while EnterDeskTop loads the desktop (its
; overlays' banks from the top down), $C0 for DkKeep's question (where
; the highest free run is: nothing taken, nothing given up); kDkLo the
; first bank of the kept desktop's overlays, kDkC of its record 0's copy
; (under them), each 0 once a bank at or above it was given out (bank W's
; Tch) or nothing is kept
kDesk:		.byte 0
kDkLo:		.byte 0
kDkC:		.byte 0

