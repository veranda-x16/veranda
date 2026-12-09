/*
 * start.c -- Veranda Composer's start after its banks (overlay 10 since
 * V662, with the pictures and disp.c: co.h; DECISIONS V244): every overlay's BSS cleared, the KC
 * table, the presets captured, the engine, a new song, the fonts, the
 * folder. main.c keeps only what must run before the overlays are there.
 *
 * MIT licence (see LICENSE).
 */
#include "co.h"

#pragma code-name ("OVERLAY10")
#pragma rodata-name ("OVL10RO")
#pragma data-name ("OVL10DATA")
#pragma bss-name ("OVL10BSS")

/*---------------------------------------------------------------
  (V244) every overlay's BSS cleared at the start: the loader copies an
  overlay's code and data into its bank, not zeros for its BSS, so a
  static with no value held whatever the bank had (the emulator now fills
  RAM with random bytes, as a real X16's is)
 ---------------------------------------------------------------*/
#define OB(n) extern char _OVL##n##BSS_RUN__[], _OVL##n##BSS_SIZE__[]
OB(2); OB(3); OB(4); OB(6); OB(7); OB(8); OB(11); OB(12); OB(13); OB(16); OB(17); OB(18); OB(19);
#ifdef CO_TEST
OB(20); OB(21); OB(22);
#endif
static void z(unsigned char b, char *a, char *n)
{
    zr_a = (unsigned int)a;
    zr_n = (unsigned int)n;
    ovl_zero(b);
}
#define ZB(b, n) z(b, _OVL##n##BSS_RUN__, _OVL##n##BSS_SIZE__)

void ovl_bss_clear(void)
{
    ZB(roll_bank, 2); ZB(drum_bank, 3); ZB(trk_bank, 4); ZB(file_bank, 6); ZB(vel_bank, 7); ZB(cor_bank, 8);
    ZB(tone_bank, 11); ZB(snd_bank, 12); ZB(smp_bank, 13); ZB(init_bank, 16); ZB(reg_bank, 17); ZB(regd_bank, 18);
    ZB(mid_bank, 19);
#ifdef CO_TEST
    ZB(test_bank, 20);
#endif
}

#ifdef CO_TEST
void t_bss(void)                        /* (V662: main.c's t_load) */
{
    if (test2_bank)
        ZB(test2_bank, 21);
    if (test3_bank)
        ZB(test3_bank, 22);
}
#endif

/* the YM2151's KC for MIDI note n (3.58 MHz: C#4, MIDI 61, is octave 4's
   first note; below MIDI 13 and above 108 the ends of its range) */
static void kc_make(void)
{
    static const unsigned char code[12] = { 0, 1, 2, 4, 5, 6, 8, 9, 10, 12, 13, 14 };
    unsigned char n, k;
    for (n = 0; n < 128; ++n) {
        k = n < 13 ? 0 : n > 108 ? 95 : n - 13;
        kc_tab[n] = (unsigned char)(((k / 12) << 4) | code[k % 12]);
    }
}

void presets_capture(void)
{
    unsigned char i;
    for (i = 0; i < 128; ++i)
        eng_cap_gm(i, PRE_GM + 26 * i);
    for (i = 0; i < NDRUM; ++i)
        eng_cap_drum(DRUM0 + i, PRE_DRUM + 28 * i);
    eng_silence();
}

/* (main.c, V244) the start after the banks: the presets, the engine, a
   new song, the fonts' capture, the folder (cr_a: started with a document) */
void init_start(void)
{
    unsigned char doc = cr_a;
    kc_make();
    presets_capture();
    eng_init();
    song_new();
    if (doc)
        strncpy(docname, (const char *)dataLongName, 63);
    far_bank = mid_bank;                /* (init.c: overlay 19, V660) */
    far_call(ft_capture);
    eng_irq_on();
    strcpy(sb, "/");
    if (!curDirName[0] || curDirName[0] != '/' || ChDir((void *)curDirName)) {
        strcpy((char *)curDirName, sb);
        ChDir(sb);
    }
    strcpy(sb, "/DOCUMENTS");
    if (!doc && !memcmp((const char *)curDirName, "/VERANDA", 8) && !ChDir(sb))
        strcpy((char *)curDirName, sb);
}
