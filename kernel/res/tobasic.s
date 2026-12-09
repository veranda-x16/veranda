; Veranda resident core: ToBASIC's hint (bank W's kernel/w/basic.s prints
; it after the ROM's cint, Veranda kept; here since V350, for bank W's
; room: the dirty-banks test kernel, gate dirty, did not fit)

.include "kernel.inc"

.export MsgKeep

.segment "RODATA"

MsgKeep:	.byte "VERANDA STAYS IN MEMORY. BACK TO IT: SYS 35328", 13
		.byte "OR ", $5E, "RBOOT (LOAD", $22, "RBOOT", $22, " AND RUN)", 13, 0
