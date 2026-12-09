; Veranda bank C (V619: from bank F, for its room): two of GEOS's disk
; calls that CMDR-DOS's FAT32 has no use for (DECISIONS V16)

.include "kernel.inc"

.export k_CalcBlksFree, k_SetDevice

.segment "CODE"

; the free space: unknown on FAT32 through CMDR-DOS: the most
k_CalcBlksFree:
	LoadW r4, $FFFF
	LoadW r3, $FFFF
	ldx #0
	rts

; only device 8
k_SetDevice:
	ldx #0
	cmp #8
	beq @r
	ldx #DEV_NOT_FOUND
@r:	rts
