/* Veranda's shared picture decoders (sdk/lib/pic; DECISIONS V300): the C
   decoders' frame store (picscale.c): bytes in RAM banks from $A000,
   picconf.h's PIC_FSBANK(n) (the store's n-th bank) and PIC_FSBANKS (how
   many). fs_at sets the place, fs_put and fs_get go on from it.
   MIT licence (see LICENSE). */
#ifndef PICFS_H
#define PICFS_H
#define PIC_FSSIZE ((unsigned long)PIC_FSBANKS << 13)
void __fastcall__ fs_at(unsigned long off);
void __fastcall__ fs_put(unsigned char b);
unsigned char fs_get(void);
#endif
