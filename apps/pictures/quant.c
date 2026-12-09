/* Veranda Pictures (DECISIONS V310, V320): the palette of the picture's own.

   The histogram (pics.s's hist_run): each pixel's colour as the nearest of
   VERA's 4,096 (q(v) = (15 v + 127) / 255 a channel), counts of 16 bits
   that stop at 65,535. Median cut over it, to the 236 entries (16, 21-255)
   when the picture fills the canvas, else 235 (21-255; 16 the theatre):

     - the boxes partition the 16 x 16 x 16 cube (box 0 all of it), so
       every cell has its box and mapping a colour is one table load;
     - the box to cut: the most pixels (the first of equals) of those with
       more than one cell in use; its cells in use by red, green, blue
       (box_scan) give the axis, the longest span in use (green, then red,
       then blue first when equal);
     - the cut: the first plane t where the pixels so far are half the
       box's or more (2 sum >= all; the last plane in use: the one before),
       then between t and the next plane in use t2: planes up to
       (t + t2) / 2 on one side;
     - each box's colour the mean of its cells (by pixels), rounded:
       (sum + n / 2) / n a channel;
     - the map (pics.s's map_near): every cell the entry of the nearest
       colour, by steps of one in a channel (a breadth-first fill from the
       colours' cells, the boxes in order): a colour the error pushed
       out of the picture's own lands on a colour near it.

   In overlay 2 (its boxes in the overlay's bank); box_scan and map_near
   map the banks they need and put this one back. (V320) The sums in
   assembly beside it (qasm.s: the planes in use, the box to cut, the cut,
   the means; 24-bit counts), the steps here as they were.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include <string.h>
#include "pictures.h"

#define NB 236

/* (qasm.s, also overlay 2) the boxes' counts (24 bits: bc0 low, bc1,
   bc2), the box scanned's planes in use (qlo, qhi: 16 and 0 for none),
   the median's cut (q_cut: qi's box on axis qa) and the means (q_mean) */
unsigned char b0[NB], b1[NB], g0[NB], g1[NB], c0[NB], c1[NB], bdone[NB];
unsigned char bc0[NB], bc1[NB], bc2[NB];
unsigned char qlo[3], qhi[3], qi, qa, qnb, qcut, qc[3];
void q_post(void);                      /* qlo, qhi from mlo, mmid, mhi */
unsigned char __fastcall__ q_best(unsigned char nb);   /* the box to cut (0xFF none) */
void q_cut(void);                       /* qcut; bc[qnb] the right part's, bc[qi] the left's */
void q_mean(void);                      /* qc: box qi's colour, (sum + n / 2) / n a channel */

/* box i's counts by axis (box_scan), and its planes in use: qlo, qhi */
static void scan(unsigned char i)
{
    bx[0] = b0[i];
    bx[1] = b1[i];
    bx[2] = g0[i];
    bx[3] = g1[i];
    bx[4] = c0[i];
    bx[5] = c1[i];
    box_scan();
    q_post();
}

static unsigned char entry(unsigned char i)
{
    if (qfull)
        return i ? 20 + i : 16;
    return 21 + i;
}

/* (V457) box 0 (set) cut into at most maxb boxes: their number */
static unsigned char cut(unsigned char maxb)
{
    unsigned char nb, i, a, e;
    bdone[0] = 0;
    scan(0);
    bc0[0] = mlo[0];                    /* (red's marginals: the whole count) */
    bc1[0] = mmid[0];
    bc2[0] = mhi[0];
    for (i = 1; i < 16; ++i) {
        unsigned long v = bc0[0] + ((unsigned int)bc1[0] << 8) + ((unsigned long)bc2[0] << 16)
            + mlo[i] + ((unsigned int)mmid[i] << 8) + ((unsigned long)mhi[i] << 16);
        bc0[0] = (unsigned char)v;
        bc1[0] = (unsigned char)(v >> 8);
        bc2[0] = (unsigned char)(v >> 16);
    }
    nb = 1;
    while (nb < maxb) {
        i = q_best(nb);
        if (i == 0xFF)
            break;
        scan(i);
        a = 1;                          /* the axis: green, red, blue first when equal */
        e = qhi[1] - qlo[1];
        if (qhi[0] - qlo[0] > e) {
            a = 0;
            e = qhi[0] - qlo[0];
        }
        if (qhi[2] - qlo[2] > e) {
            a = 2;
            e = qhi[2] - qlo[2];
        }
        if (!e) {
            bdone[i] = 1;
            continue;
        }
        qi = i;
        qa = a;
        qnb = nb;
        q_cut();
        b0[nb] = b0[i];
        b1[nb] = b1[i];
        g0[nb] = g0[i];
        g1[nb] = g1[i];
        c0[nb] = c0[i];
        c1[nb] = c1[i];
        bdone[nb] = 0;
        if (a == 0) {
            b1[i] = qcut;
            b0[nb] = qcut + 1;
        } else if (a == 1) {
            g1[i] = qcut;
            g0[nb] = qcut + 1;
        } else {
            c1[i] = qcut;
            c0[nb] = qcut + 1;
        }
        ++nb;
    }
    return nb;
}

void quantise(void)
{
    unsigned char nb, i, e;
    b0[0] = g0[0] = c0[0] = 0;
    b1[0] = g1[0] = c1[0] = 15;
    nb = cut(qfull ? 236 : 235);
    qn = nb;
    /* the colours, the map */
    memset(pal12, 0, sizeof pal12);
    if (!qfull)
        pal12[THEATRE] = 0x223;
    for (i = 0; i < nb; ++i) {
        scan(i);
        qi = i;
        q_mean();
        e = entry(i);
        pal12[e] = (unsigned int)qc[0] << 8 | qc[1] << 4 | qc[2];
        pr8[e] = qc[0] * 17;
        pg8[e] = qc[1] * 17;
        pb8[e] = qc[2] * 17;
        seed_e[i] = e;
        seed_h[i] = qc[0];
        seed_l[i] = qc[1] << 4 | qc[2];
    }
    nseed = nb;
    map_near();
}

/* (V457) the wallpaper's palette rows from the histogram of its cards'
   colours (bank hbank, as hist_run's): the cube cut into at most 9 boxes
   (the rows), then each row's box into at most 9 (its colours, the means
   of their cells); into orow (main RAM): its byte 0 the rows, 1-9 each
   row's colours, from 16 each row's box (6 bytes: r0 r1 g0 g1 b0 b1),
   from 80 the colours ($0RGB, a row 9 words) */
static unsigned char wbox[54], wnc[9];
static unsigned int wcol[81];

void wall_cut(void)
{
    unsigned char nr, r, n, i, k;
    b0[0] = g0[0] = c0[0] = 0;
    b1[0] = g1[0] = c1[0] = 15;
    nr = cut(9);
    for (r = 0, k = 0; r < nr; ++r, k += 6) {   /* (indices alone: cc65's -O mixed a pointer's
                                                   byte into one: V457) */
        wbox[k] = b0[r];
        wbox[k + 1] = b1[r];
        wbox[k + 2] = g0[r];
        wbox[k + 3] = g1[r];
        wbox[k + 4] = c0[r];
        wbox[k + 5] = c1[r];
    }
    for (r = 0, k = 0; r < nr; ++r, k += 6) {
        b0[0] = wbox[k];
        b1[0] = wbox[k + 1];
        g0[0] = wbox[k + 2];
        g1[0] = wbox[k + 3];
        c0[0] = wbox[k + 4];
        c1[0] = wbox[k + 5];
        n = cut(9);
        wnc[r] = n;
        for (i = 0; i < n; ++i) {
            scan(i);
            qi = i;
            q_mean();
            wcol[r * 9 + i] = (unsigned int)qc[0] << 8 | qc[1] << 4 | qc[2];
        }
    }
    orow[0] = nr;
    memcpy(orow + 1, wnc, 9);
    memcpy(orow + 16, wbox, 54);
    memcpy(orow + 80, wcol, 162);
}

/*---------------------------------------------------------------- the bars' ink */
#include "bars.h"

/* (V455) a part of the bars' ink into orow (main RAM: WBitmapUp reads it
   there; in overlay 2, beside the palette's code: ui.c's call2): inkpart 0 the sign, 1 and 2 the bottom bar's rows 0-11, 12-23 */
unsigned char ink11(void)
{
    if (!inkpart)
        memcpy(orow, bar_sign, sizeof bar_sign);
    else
        memcpy(orow, bar_ink + (inkpart - 1) * 480, 480);
    return 0;
}

