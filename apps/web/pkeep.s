; Veranda Web: ln over a picture pass's slices (the decoders read the file
; through it), kept in overlay 14's bank (DECISIONS V411: overlay 12's room
; for the modem's pictures); pic.c copies it there and back with BankCopy.
; MIT licence (see LICENSE).
.export _lnkeep
.segment "OVL14BSS"
_lnkeep: .res 256
