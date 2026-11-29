/* pics.h -- Veranda Composer's pictures: written by mkpics.py (do not edit):
   each one's address in its overlay's bank, its width and height in cards */
#ifndef PICS_H
#define PICS_H
#define PICS_OVL9 9
#define P_CTRL 0xA000  /* overlay 9, 80 x 4 */
#define P_VIEW 0xAA00  /* overlay 9, 80 x 3 */
#define P_ROLLHDR 0xB180  /* overlay 9, 64 x 4 */
#define PICS_OVL10 10
#define P_I32_PIANO 0xA000  /* overlay 10, 4 x 4 */
#define P_I32_CHROM 0xA080  /* overlay 10, 4 x 4 */
#define P_I32_ORGAN 0xA100  /* overlay 10, 4 x 4 */
#define P_I32_GUITAR 0xA180  /* overlay 10, 4 x 4 */
#define P_I32_BASS 0xA200  /* overlay 10, 4 x 4 */
#define P_I32_STRINGS 0xA280  /* overlay 10, 4 x 4 */
#define P_I32_ENSEMBLE 0xA300  /* overlay 10, 4 x 4 */
#define P_I32_BRASS 0xA380  /* overlay 10, 4 x 4 */
#define P_I32_REED 0xA400  /* overlay 10, 4 x 4 */
#define P_I32_PIPE 0xA480  /* overlay 10, 4 x 4 */
#define P_I32_LEAD 0xA500  /* overlay 10, 4 x 4 */
#define P_I32_PAD 0xA580  /* overlay 10, 4 x 4 */
#define P_I32_FX 0xA600  /* overlay 10, 4 x 4 */
#define P_I32_ETHNIC 0xA680  /* overlay 10, 4 x 4 */
#define P_I32_PERCS 0xA700  /* overlay 10, 4 x 4 */
#define P_I32_SFX 0xA780  /* overlay 10, 4 x 4 */
#define P_I32_DRUMS 0xA800  /* overlay 10, 4 x 4 */
#define P_I32_SAMPLE 0xA880  /* overlay 10, 4 x 4 */
#define P_I32_KEYS 0xA900  /* overlay 10, 4 x 4 */
#define P_I32_ARP 0xA980  /* overlay 10, 4 x 4 */
#define P_I32_BELLS 0xAA00  /* overlay 10, 4 x 4 */
#define P_I32_CHOIR 0xAA80  /* overlay 10, 4 x 4 */
#define P_I16_KICK 0xAB00  /* overlay 10, 2 x 2 */
#define P_I16_SNARE 0xAB20  /* overlay 10, 2 x 2 */
#define P_I16_HAT 0xAB40  /* overlay 10, 2 x 2 */
#define P_I16_OHAT 0xAB60  /* overlay 10, 2 x 2 */
#define P_I16_CLAP 0xAB80  /* overlay 10, 2 x 2 */
#define P_I16_TOM 0xABA0  /* overlay 10, 2 x 2 */
#define P_I16_CRASH 0xABC0  /* overlay 10, 2 x 2 */
#define P_I16_WAVE 0xABE0  /* overlay 10, 2 x 2 */
#define P_I16_PENCIL 0xAC00  /* overlay 10, 2 x 2 */
#define P_I16_ARROW 0xAC20  /* overlay 10, 2 x 2 */
#define P_I16_ERASER 0xAC40  /* overlay 10, 2 x 2 */
#define P_I16_BRUSH 0xAC60  /* overlay 10, 2 x 2 */
#define P_I16_TRACKS 0xAC80  /* overlay 10, 2 x 2 */
#define P_I16_NOTES 0xACA0  /* overlay 10, 2 x 2 */
#define P_I16_PADS 0xACC0  /* overlay 10, 2 x 2 */
#define P_I16_SHELF 0xACE0  /* overlay 10, 2 x 2 */
#define P_I16_MIXER 0xAD00  /* overlay 10, 2 x 2 */
#define P_I16_KNOBS 0xAD20  /* overlay 10, 2 x 2 */
#define P_I16_SPEAKER 0xAD40  /* overlay 10, 2 x 2 */
#define P_I16_METRO 0xAD60  /* overlay 10, 2 x 2 */
#define P_I16_HIT 0xAD80  /* overlay 10, 2 x 2 */
#define P_I16_LOOP 0xADA0  /* overlay 10, 2 x 2 */
#define P_I16_ONESHOT 0xADC0  /* overlay 10, 2 x 2 */
#define P_I16_PLAY 0xADE0  /* overlay 10, 2 x 2 */
#define P_I16_STAR 0xAE00  /* overlay 10, 2 x 2 */
#define P_I16_MIC 0xAE20  /* overlay 10, 2 x 2 */
#define P_KNOB0 0xAE40  /* overlay 10, 3 x 3 */
#define P_KNOB1 0xAE88  /* overlay 10, 3 x 3 */
#define P_KNOB2 0xAED0  /* overlay 10, 3 x 3 */
#define P_KNOB3 0xAF18  /* overlay 10, 3 x 3 */
#define P_KNOB4 0xAF60  /* overlay 10, 3 x 3 */
#define P_KNOB5 0xAFA8  /* overlay 10, 3 x 3 */
#define P_KNOB6 0xAFF0  /* overlay 10, 3 x 3 */
#define P_KNOB7 0xB038  /* overlay 10, 3 x 3 */
#define P_KNOB8 0xB080  /* overlay 10, 3 x 3 */
#define P_KNOB9 0xB0C8  /* overlay 10, 3 x 3 */
#define P_KNOB10 0xB110  /* overlay 10, 3 x 3 */
#define P_KNOB11 0xB158  /* overlay 10, 3 x 3 */
#define P_KNOB12 0xB1A0  /* overlay 10, 3 x 3 */
#define P_KNOB13 0xB1E8  /* overlay 10, 3 x 3 */
#define P_KNOB14 0xB230  /* overlay 10, 3 x 3 */
#define P_KNOB15 0xB278  /* overlay 10, 3 x 3 */
#define P_KNOB16 0xB2C0  /* overlay 10, 3 x 3 */
#define P_KNOBB0 0xB308  /* overlay 10, 3 x 3 */
#define P_KNOBB1 0xB350  /* overlay 10, 3 x 3 */
#define P_KNOBB2 0xB398  /* overlay 10, 3 x 3 */
#define P_KNOBB3 0xB3E0  /* overlay 10, 3 x 3 */
#define P_KNOBB4 0xB428  /* overlay 10, 3 x 3 */
#define P_KNOBB5 0xB470  /* overlay 10, 3 x 3 */
#define P_KNOBB6 0xB4B8  /* overlay 10, 3 x 3 */
#define P_KNOBB7 0xB500  /* overlay 10, 3 x 3 */
#define P_KNOBB8 0xB548  /* overlay 10, 3 x 3 */
#define P_KNOBB9 0xB590  /* overlay 10, 3 x 3 */
#define P_KNOBB10 0xB5D8  /* overlay 10, 3 x 3 */
#define P_KNOBB11 0xB620  /* overlay 10, 3 x 3 */
#define P_KNOBB12 0xB668  /* overlay 10, 3 x 3 */
#define P_KNOBB13 0xB6B0  /* overlay 10, 3 x 3 */
#define P_KNOBB14 0xB6F8  /* overlay 10, 3 x 3 */
#define P_KNOBB15 0xB740  /* overlay 10, 3 x 3 */
#define P_KNOBB16 0xB788  /* overlay 10, 3 x 3 */
#define PICS_OVL14 14
#define P_KBD_TRY 0xA000  /* overlay 14, 24 x 7 */
#define P_KBD_SND 0xA540  /* overlay 14, 58 x 7 */
#define P_KBD_SMP 0xB1F0  /* overlay 14, 53 x 4 */
#define P_I32(n) (P_I32_PIANO + 128 * (n))   /* I32 order: piano chrom organ guitar bass strings ensemble brass reed pipe lead pad fx ethnic percs sfx drums sample keys arp bells choir */
#define P_I16(n) (P_I16_KICK + 32 * (n))     /* I16 order: kick snare hat ohat clap tom crash wave pencil arrow eraser brush tracks notes pads shelf mixer knobs speaker metro hit loop oneshot play star mic */
#define P_KNOB(n) (P_KNOB0 + 72 * (n))
#define P_KNOBB(n) (P_KNOBB0 + 72 * (n))   /* bipolar: the arc from the top */
#define PI_PIANO 0
#define PI_CHROM 1
#define PI_ORGAN 2
#define PI_GUITAR 3
#define PI_BASS 4
#define PI_STRINGS 5
#define PI_ENSEMBLE 6
#define PI_BRASS 7
#define PI_REED 8
#define PI_PIPE 9
#define PI_LEAD 10
#define PI_PAD 11
#define PI_FX 12
#define PI_ETHNIC 13
#define PI_PERCS 14
#define PI_SFX 15
#define PI_DRUMS 16
#define PI_SAMPLE 17
#define PI_KEYS 18
#define PI_ARP 19
#define PI_BELLS 20
#define PI_CHOIR 21
#define PS_KICK 0
#define PS_SNARE 1
#define PS_HAT 2
#define PS_OHAT 3
#define PS_CLAP 4
#define PS_TOM 5
#define PS_CRASH 6
#define PS_WAVE 7
#define PS_PENCIL 8
#define PS_ARROW 9
#define PS_ERASER 10
#define PS_BRUSH 11
#define PS_TRACKS 12
#define PS_NOTES 13
#define PS_PADS 14
#define PS_SHELF 15
#define PS_MIXER 16
#define PS_KNOBS 17
#define PS_SPEAKER 18
#define PS_METRO 19
#define PS_HIT 20
#define PS_LOOP 21
#define PS_ONESHOT 22
#define PS_PLAY 23
#define PS_STAR 24
#define PS_MIC 25
#endif
