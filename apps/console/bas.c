/* Veranda Console (DECISIONS V402): BASIC, LOW's part. A line without a
   command is VeraBASIC: the front end gives the runtime its text (vt_src,
   a run of banks: ideshare.h IR_RUN) and the runtime tokenizes, prepares
   and runs it in the console, then comes back (ide_res). The program in
   memory is its lines as text ("10 PRINT X", LF after each; lines without
   a number come from a LOAD), in a run of banks (prog_b, up to 8, 64 KB):

     a line typed     its text, then END and the program (so GOTO, GOSUB,
                      CALL and the program's SUBs and FUNCTIONs work from
                      it); if the program does not prepare, the line alone
     RUN [n]          the program (n: "GOTO n" first), its variables
                      cleared (bas2.c)
   The variables live on between them: vbcon.s keeps every plain
   variable's value at a run's end and gives them to the next by name.
   Here what maps the banks (the program's, the text's, the screen's); the
   commands on the program are bank B_HELP's (bas2.c).

   MIT licence (LICENSE). */
#include <string.h>
#include "con.h"
#include "bas.h"

unsigned char prog_b, prog_nb, running;
unsigned int prog_len;
char prog_name[PATHMAX + 1];
unsigned char kind, pre, bad;
extern unsigned char scr_kept;
void typeahead(void);
static char imm[LMAX + 2];
static unsigned char sb, sn;            /* the text being made: its banks */
static unsigned int so;

void bas_init(void)
{
    prog_b = BankAlloc(1);
    prog_nb = prog_b ? 1 : 0;
}

/*---------------------------------------------------------------
  the program's bytes
 ---------------------------------------------------------------*/
unsigned char __fastcall__ pget(unsigned int o)
{
    unsigned char c;
    RAMBANK = prog_b + (unsigned char)(o >> 13);
    c = *(unsigned char *)(0xA000 + (o & 0x1FFF));
    RAMBANK = appBank;
    return c;
}

void __fastcall__ pput(unsigned int o, unsigned char c)
{
    RAMBANK = prog_b + (unsigned char)(o >> 13);
    *(unsigned char *)(0xA000 + (o & 0x1FFF)) = c;
    RAMBANK = appBank;
}

/* room for need bytes (a bigger run, the text copied) */
unsigned char __fastcall__ room(unsigned long need)
{
    unsigned char n, b, i;
    if (need >= 0xFF00)
        return 0;
    n = (unsigned char)((need + 8191) >> 13);
    if (!n)
        n = 1;
    if (n <= prog_nb)
        return 1;
    b = BankAlloc(n);
    if (!b)
        return 0;
    for (i = 0; i < prog_nb; ++i)
        BankCopy((void *)0xA000, (void *)0xA000, 8192, prog_b + i, b + i);
    if (prog_b)
        BankFree(prog_b);
    prog_b = b;
    prog_nb = n;
    return 1;
}

/* the line at o: its number (lnum_n, 0 none), the offset of its text
   (lnum_t); its end */
unsigned int lnum_n, lnum_t;
unsigned int __fastcall__ lnum(unsigned int o)
{
    unsigned long n = 0;
    unsigned char c, any = 0;
    while (o < prog_len && (c = pget(o)) >= '0' && c <= '9') {
        n = n * 10 + (c - '0');
        ++o;
        any = 1;
    }
    lnum_n = any ? (unsigned int)n : 0;
    if (any && o < prog_len && pget(o) == ' ')
        ++o;
    lnum_t = o;
    while (o < prog_len && pget(o) != 10)
        ++o;
    return o < prog_len ? o + 1 : o;
}

unsigned int bas_lines(void)
{
    unsigned int o = 0, n = 0;
    while (o < prog_len) {
        o = lnum(o);
        ++n;
    }
    return n;
}

/*---------------------------------------------------------------
  the text given to the runtime
 ---------------------------------------------------------------*/
void __fastcall__ sput(unsigned char c)
{
    RAMBANK = sb + (unsigned char)(so >> 13);
    *(unsigned char *)(0xA000 + (so & 0x1FFF)) = c;
    RAMBANK = appBank;
    ++so;
}

void __fastcall__ sputs(const char *s)
{
    while (*s)
        sput(*s++);
}

unsigned char __fastcall__ sbegin(unsigned long len)
{
    if (len >= 0xFF00) {
        scr_line("The program is too big (64 KB of text at most).");
        return 0;
    }
    sn = (unsigned char)((len + 8191) >> 13);
    if (!sn)
        sn = 1;
    sb = BankAlloc(sn);
    if (!sb) {
        scr_line("Not enough memory (RAM banks).");
        return 0;
    }
    so = 0;
    return 1;
}

void sprog(void)
{
    unsigned int i;
    for (i = 0; i < prog_len; ++i)
        sput(pget(i));
    if (prog_len && pget(prog_len - 1) != 10)
        sput(10);
}

void __fastcall__ send(const char *name)
{
    vt_src = sb;
    vt_srclen = so;
    strcpy(docname, name);
    running = 1;
    cur_on = 0;
    sel_on = 0;
    scr_show();
    ide_req = IR_RUN;
}

static void imm_send(void)
{
    unsigned char with = kind == 1 && prog_len && !bad;
    if (!sbegin((unsigned long)strlen(imm) + 6 + (with ? prog_len : 0)))
        return;
    sputs(imm);
    sput(10);
    pre = 0;
    if (with) {
        sputs("END\n");
        sprog();
        pre = 2;
    }
    send("BASIC");
}

void __fastcall__ bas_imm(const char *s)
{
    strcpy(imm, s);
    kind = 1;
    imm_send();
}

void bas_clr(void)
{
    unsigned char i;
    for (i = 0; i < 2; ++i)
        if (con_sv[i]) {
            RAMBANK = con_sv[i];
            *(unsigned int *)0xA000 = 0;
            RAMBANK = appBank;
        }
}

void bas_new(void)
{
    prog_len = 0;
    prog_name[0] = 0;
    bad = 0;
    if (prog_nb > 1) {
        BankFree(prog_b);
        bas_init();
    }
    bas_clr();
}

/* the k-th line of the program (from 1): its number (0 none) */
static unsigned int nth_num(unsigned int k)
{
    unsigned int o = 0;
    while (o < prog_len && --k)
        o = lnum(o);
    lnum(o);
    return lnum_n;
}

/* the runtime's answer (ide_res): its message, then the prompt */
void bas_back(void)
{
    char *m = vt_msg;
    unsigned int k;
    running = 0;
    if (!scr_kept)                      /* (the program drew its own windows) */
        scr_window();
    else
        scr_bar();
    scr_status(0);
    if (ide_res == IA_ERR) {            /* "Line n: ..." from the tokenizer and prepare */
        if (!memcmp(m, "Line ", 5)) {
            m += 5;
            while (*m >= '0' && *m <= '9')
                ++m;
            if (*m == ':')
                ++m;
            m = skipb(m);
        }
        k = vt_erl;
        scr_endl();
        if (kind == 1 && pre && k > 1) {
            bad = 1;                    /* the program's: the line again, alone */
            kind = 2;
            imm_send();
            return;
        }
        if (kind == 3 && k > pre) {
            k = nth_num(k - pre);
            if (k) {
                scr_puts("Line ");
                scr_putu(k, 0);
                scr_puts(": ");
            }
        }
        scr_line(m);
    } else if (ide_res == IA_LOAD) {
        scr_endl();
        scr_line(vt_msg);
    } else if ((ide_res == IA_STOP || ide_res == IA_RTERR) && kind != 3 && vb_esrc == 1 && !ccol && ccy) {
        /* a line's own error: "in line 1" left out */
        static char row[W + 1];
        unsigned char r = ctop + ccy - 1, n;
        unsigned char *p;
        if (r >= H)
            r -= H;
        p = (unsigned char *)0xA000 + r * W;
        RAMBANK = cbank;
        memcpy(row, p, W);
        RAMBANK = appBank;
        for (n = W; n && row[n - 1] == ' '; --n)
            ;
        row[n] = 0;
        if (n > 11 && !strcmp(row + n - 11, ", in line 1"))
            memset(row + n - 11, ' ', 11);
        else if (!strcmp(row, "Stopped in line 1"))
            memset(row + 7, ' ', 10);
        RAMBANK = cbank;
        memcpy(p, row, n);
        RAMBANK = appBank;
        cdirty[ccy - 1] = 1;
    }
    prompt();
    typeahead();                        /* (keys typed meanwhile) */
}

/*---------------------------------------------------------------
  the doors to bas2.c (B_HELP)
 ---------------------------------------------------------------*/
void b_line(void), b_run(void), b_list(void), b_step(void), b_load(void), b_save(void);
void __fastcall__ bas_line(char *s) { xa = s; XCALL(B_HELP, b_line); }
void __fastcall__ bas_run(char *a) { xa = a; XCALL(B_HELP, b_run); }
void __fastcall__ bas_list(char *a) { xa = a; XCALL(B_HELP, b_list); }
void list_step(void) { XCALL(B_HELP, b_step); }
void __fastcall__ bas_load(char *a, unsigned char run) { xa = a; xb = run; XCALL(B_HELP, b_load); }
void __fastcall__ bas_save(char *a) { xa = a; XCALL(B_HELP, b_save); }
