/* Veranda Assembler: the RAM banks' parts, the text pool and the error
   list (DECISIONS V750). Portable: the X16 program and the PC's driver.

   The banks, from the first: the output image (OUT_BANKS), the
   anonymous labels (1), the errors (1), then the text pool growing up
   and the symbols growing down from the last; they meet when the source
   and its symbols fill the banks.

   MIT licence (see LICENSE). */
#include <string.h>
#include "as.h"

unsigned char b_out, b_anon, b_err, b_text0, b_textn, b_sym0, b_low;
unsigned char tp_bank;
unsigned int tp_addr;
unsigned int nerr, nwarn;
unsigned char nerr1;
unsigned char nfiles;
char fname[MAXFILES][24];
unsigned char fbank[MAXFILES];
unsigned int faddr[MAXFILES];
const char *io_msg;
static unsigned int nmsg;

/* 0: too few banks */
unsigned char mem_init(unsigned char first, unsigned char count)
{
    if (count < OUT_BANKS + 2 + 2 + 3)
        return 0;
    b_out = first;
    b_anon = first + OUT_BANKS;
    b_err = b_anon + 1;
    b_text0 = b_err + 1;
    b_sym0 = first + count - 1;
    b_low = b_sym0 - builtin_banks + 1;
    b_textn = b_sym0;
    return 1;
}

/* the text pool: a byte at its end; 0 when it would meet the symbols */
unsigned char FASTCALL tp_put(unsigned char c)
{
    unsigned char ob;
    if (tp_addr == BANKEND) {
        if (tp_bank + 1 >= b_low)
            return 0;
        ++tp_bank;
        tp_addr = 0xA000;
    }
    ob = CURB;
    MAPB(tp_bank);
    POKE(tp_addr, c);
    MAPB(ob);
    ++tp_addr;
    return 1;
}

static const char *last_msg;
static unsigned int last_line;
static unsigned char last_file;

static unsigned char rec[ERR_SIZE];
/* 0: the same message again on the line (not counted either) */
static unsigned char FASTCALL add(const char *msg, const char *arg, unsigned char n, unsigned char kind)
{
    unsigned int a;
    unsigned char k, f = cur_file, ob;
    if (nmsg && msg == last_msg && cur_line == last_line && f == last_file && !arg)
        return 0;
    if (nmsg >= ERR_MAX)
        return 1;
    last_msg = msg;
    last_line = cur_line;
    last_file = f;
    /* (the record built in main RAM first: msg may be in an overlay's
       bank, which mapping b_err hides) */
    rec[0] = f;
    rec[1] = cur_line & 255;
    rec[2] = cur_line >> 8;
    rec[3] = kind;
    for (k = 4; *msg && k < ERR_SIZE - 2; ++k)
        rec[k] = *msg++;
    if (arg) {
        rec[k++] = ' ';
        for (; n && k < ERR_SIZE - 2; --n)
            rec[k++] = *arg++;
    }
    rec[k] = 0;
    a = 0xA000 + nmsg * ERR_SIZE;
    ob = CURB;
    MAPB(b_err);
#ifdef __CC65__
    memcpy((void *)a, rec, k + 1);
#else
    memcpy(&hmem[hcur][a - 0xA000u], rec, k + 1);
#endif
    MAPB(ob);
    ++nmsg;
    return 1;
}

void FASTCALL err(const char *msg)
{
    if (!final)
        return;
    if (add(msg, 0, 0, 0))
        ++nerr;
}

void FASTCALL err1(const char *msg)
{
    if (pass != 1)
        return;
    if (add(msg, 0, 0, 0)) {
        ++nerr;
        ++nerr1;
    }
}

void FASTCALL errs(const char *msg, const char *arg, unsigned char n)
{
    if (!final)
        return;
    if (add(msg, arg, n, 0))
        ++nerr;
}

void FASTCALL warn(const char *msg)
{
    if (!final)
        return;
    if (add(msg, 0, 0, 1))
        ++nwarn;
}

/* (core.c at each pass's start) the list back to pass 1's */
void msg_reset(void)
{
    nmsg = nerr1 < ERR_MAX ? nerr1 : ERR_MAX;
    last_msg = 0;
}

/* (after the last pass) the list in the order of the files and lines:
   pass 1's errors came first (an insertion sort: 127 at most) */
void msg_sort(void)
{
    static unsigned char t[ERR_SIZE];
    unsigned int i, j, a, b;
    unsigned long ki, kj;
    unsigned char ob = CURB;
    MAPB(b_err);
    for (i = 1; i < nmsg; ++i) {
        a = 0xA000 + i * ERR_SIZE;
        ki = (unsigned long)PK(a) << 16 | PK(a + 1) | (unsigned int)PK(a + 2) << 8;
        for (j = i; j > 0; --j) {
            b = 0xA000 + (j - 1) * ERR_SIZE;
            kj = (unsigned long)PK(b) << 16 | PK(b + 1) | (unsigned int)PK(b + 2) << 8;
            if (kj <= ki)
                break;
        }
        if (j == i)
            continue;
        /* record i to j, j .. i - 1 one up */
        b = 0xA000 + j * ERR_SIZE;
        for (ki = 0; ki < ERR_SIZE; ++ki)
            t[ki] = PK(a + ki);
        for (a = 0xA000 + i * ERR_SIZE + ERR_SIZE - 1; a >= b + ERR_SIZE; --a)
            POKE(a, PK(a - ERR_SIZE));
        for (ki = 0; ki < ERR_SIZE; ++ki)
            POKE(b + ki, t[ki]);
    }
    MAPB(ob);
}

unsigned int msg_count(void)
{
    return nmsg;
}

/* a new file in the text pool at its end (the platform's file_load then
   puts its bytes and a 0): its index, 255 when there are too many */
unsigned char FASTCALL file_new(const char *name)
{
    unsigned char n = (unsigned char)strlen(name);
    if (nfiles == MAXFILES) {
        io_msg = "Too many files (.include)";
        return 255;
    }
    if (n > 23)
        name += n - 23;
    strcpy(fname[nfiles], name);
    fbank[nfiles] = tp_bank;
    faddr[nfiles] = tp_addr;
    if (tp_addr == BANKEND) {
        /* (get_raw moves to the next bank by itself) */
    }
    return nfiles++;
}

/* n bytes to the text pool; 0 when it is full */
unsigned char FASTCALL tp_block(const unsigned char *p, unsigned int n)
{
    unsigned int k;
    unsigned char ob = CURB;
    while (n) {
        if (tp_addr == BANKEND) {
            if (tp_bank + 1 >= b_low) {
                MAPB(ob);
                return 0;
            }
            ++tp_bank;
            tp_addr = 0xA000;
        }
        k = BANKEND - tp_addr;
        if (k > n)
            k = n;
        MAPB(tp_bank);
#ifdef __CC65__
        memcpy((void *)tp_addr, p, k);
#else
        memcpy(&hmem[hcur][tp_addr - 0xA000u], p, k);
#endif
        tp_addr += k;
        p += k;
        n -= k;
    }
    MAPB(ob);
    return 1;
}
