/* Veranda Assembler: the core's shared declarations (DECISIONS V750).

   A two-pass assembler for a subset of ca65's syntax (docs/manual/
   assembler.md), written in portable C: the same files build the X16
   program (cc65) and the PC's test driver (tests/asm_host.c, gcc), which
   the gate runs beside ca65.

   Memory: everything large is in RAM banks at $A000 (8 KB each): the
   source text (files and macro bodies), the symbols, the anonymous
   labels, the errors and the output image. MAPB maps a bank; PK/POKE
   read and write in it. On the PC the banks are an array.

   MIT licence (see LICENSE). */
#ifndef AS_H
#define AS_H

#ifdef __CC65__
#define MAPB(b) (*(volatile unsigned char *)0 = (b))
#define PK(a) (*(unsigned char *)(a))
#define POKE(a, v) (*(unsigned char *)(a) = (v))
#define CURB (*(volatile unsigned char *)0)
#define FASTCALL __fastcall__
#else
extern unsigned char hmem[256][8192];
extern unsigned char hcur;
#define MAPB(b) (hcur = (b))
#define PK(a) (hmem[hcur][(unsigned int)(a) - 0xA000u])
#define POKE(a, v) (hmem[hcur][(unsigned int)(a) - 0xA000u] = (unsigned char)(v))
#define CURB hcur
#define FASTCALL
#endif

#define BANKEND 0xC000u

#ifdef __CC65__
typedef long s32;
typedef unsigned long u32;
#else
#include <stdint.h>
typedef int32_t s32;
typedef uint32_t u32;
#endif
typedef unsigned short u16;

/* ---- the banks (mem.c) */
extern unsigned char bank_dir;          /* the directives' code (dir.c; the X16's overlay 1) */
extern unsigned char bank_expr;         /* (the X16) expr.c's code: overlay 7 */
extern unsigned char b_out;             /* the output image: OUT_BANKS banks */
#define OUT_BANKS 5                     /* 40 KB: $0801-$9EFF at most */
extern unsigned char b_anon;            /* the anonymous labels: 4 bytes each */
extern unsigned char b_err;             /* the errors: ERR_SIZE bytes each */
extern unsigned char b_text0, b_textn;  /* the text pool: b_text0 .. */
extern unsigned char b_sym0;            /* the symbols' first bank (they grow down) */
extern unsigned char b_low;             /* the lowest bank the symbols may take */
extern unsigned char tp_bank;           /* the text pool's end */
extern unsigned int tp_addr;

unsigned char mem_init(unsigned char first, unsigned char count);
unsigned char FASTCALL tp_put(unsigned char c);    /* 0: no room */
unsigned char FASTCALL tp_block(const unsigned char *p, unsigned int n);
unsigned char FASTCALL file_new(const char *name);   /* a file at the pool's end: its index, 255 */

/* ---- errors */
#define ERR_SIZE 64
#define ERR_MAX 127
extern unsigned int nerr, nwarn;
extern unsigned char nerr1;             /* pass 1's (kept) */
void FASTCALL err(const char *msg);     /* the final pass's */
void FASTCALL err1(const char *msg);    /* pass 1's (a size cannot be known) */
void FASTCALL errs(const char *msg, const char *arg, unsigned char n);  /* "msg 'arg'" */
void FASTCALL warn(const char *msg);
void msg_reset(void);                   /* the list back to pass 1's errors */
void msg_sort(void);                    /* the list by file and line */
unsigned int msg_count(void);
/* an error's record in b_err: 0 the file, 1-2 the line, 3 kind (0 error,
   1 warning), 4.. the text, 0-terminated */

/* ---- the source files */
#define MAXFILES 16
#define NAMELEN 64
extern unsigned char nfiles;
extern char fname[MAXFILES][24];       /* for messages: the name's last 23 characters */
extern unsigned char fbank[MAXFILES];
extern unsigned int faddr[MAXFILES];
/* load a file into the text pool (the platform's: x16io.c, asm_host.c);
   0 and the file's index, else 255 (msg says why) */
unsigned char FASTCALL file_load(const char *name);
unsigned char FASTCALL incbin_open(const char *name);       /* 0: no such file */
int incbin_byte(void);                  /* -1 at the end */
void incbin_close(void);
extern const char *io_msg;

/* ---- tokens (lex.c) */
#define MAXTOK 64
enum {
    T_END, T_ID, T_LOCAL, T_DIR, T_NUM, T_STR, T_ANON, T_FUNC,
    T_COMMA, T_HASH, T_LP, T_RP, T_COLON, T_ASSIGN, T_LBRACE, T_RBRACE,
    /* operators: their precedence in lex.c's prec[] */
    T_PLUS, T_MINUS, T_STAR, T_SLASH, T_MOD, T_AND, T_OR, T_XOR, T_SHL, T_SHR,
    T_EQ, T_NE, T_LT, T_GT, T_LE, T_GE, T_LAND, T_LOR, T_LXOR, T_NOT, T_TILDE,
    T_BAD
};
extern unsigned char ntok;
extern unsigned char tt[MAXTOK];        /* the type */
extern s32 tv[MAXTOK];                 /* a number, a directive's or function's id, an anonymous reference */
extern unsigned char tb[MAXTOK];        /* the start in line[] */
extern unsigned char tn[MAXTOK];        /* the length */
extern u16 th[MAXTOK];         /* an identifier's hash */
extern char line[256];
extern const unsigned char prec[];
void tokenize(void);
unsigned char FASTCALL mnem_find(unsigned char t);     /* the token's mnemonic + 1, 0 none */
extern unsigned char mn_digit;          /* bbr0..smb7: the digit */
#define HASH_STEP(h, c) ((h) = (u16)((u16)(((h) << 3) ^ ((h) >> 8)) + (unsigned char)(c)))
#define NBUCKETS 1024

/* directives and functions (tv of T_DIR, T_FUNC) */
enum {
    D_BYTE, D_WORD, D_DBYT, D_DWORD, D_LOBYTES, D_HIBYTES, D_RES, D_ASCIIZ, D_INCLUDE, D_INCBIN,
    D_ORG, D_SEGMENT, D_CODE, D_RODATA, D_DATA, D_BSS, D_ZEROPAGE, D_MACRO, D_ENDMACRO, D_EXITMACRO,
    D_IF, D_IFDEF, D_IFNDEF, D_IFBLANK, D_IFNBLANK, D_IFCONST, D_ELSE, D_ELSEIF, D_ENDIF,
    D_ERROR, D_WARNING, D_OUT, D_IGNORE, D_REPEAT, D_ENDREP, D_SET, D_PROC, D_ENDPROC, D_RELOC,
    D_ALIGN, D_DEFINE, D_LOCAL, D_ASSERT, D_FATAL,
    F_LOBYTE, F_HIBYTE, F_BANKBYTE, F_LOWORD, F_HIWORD, F_DEFINED, F_PARAMCOUNT, F_BLANK,
    F_STRLEN, F_MIN, F_MAX, F_CONST, F_ASIZE
};

/* ---- symbols (sym.c) */
/* a record (in the symbol banks, never across a bank's end):
   0-1 the next's address, 2 its bank index (0-1: 0 none), 3-6 the value,
   7 flags, 8 the segment (0 a constant, 1-4 relative to CODE ... BSS,
   $FF a relative value that is not a label + a number), 9-12 the
   statement that defined it, 13 the name's length, 14.. the name */
#define SF_DEF   0x01                   /* defined */
#define SF_LABEL 0x02                   /* a label (its address) */
#define SF_ZP    0x04                   /* its address size is zero page (from < > ^) */
#define SF_BUILT 0x08                   /* built in (veranda.inc, x16hw.inc): the source may define it again */
#define SF_MACRO 0x10                   /* a macro: the value its body (bank index, address) */
#define SF_SET   0x20                   /* .set: may be assigned again */
#define SF_FWD   0x40                   /* read before its definition in this pass */
#define SF_UNKV  0x80                   /* its value was not known at its definition (a forward reference in it) */
extern unsigned char s_bank;            /* the record found: its bank (absolute), 0 none */
extern unsigned int s_addr;
extern s32 s_val;
extern unsigned char s_flags, s_seg;
extern u32 s_def;
extern char sname[72];                  /* the name looked up (a cheap local's with its scope) */
extern unsigned char snlen;
extern u16 shash;
void sym_reset(void);                   /* the built-in symbols only */
unsigned char sym_find(void);           /* sname, snlen, shash; 1 found (s_* read) */
unsigned char sym_new(void);            /* after a sym_find that failed: 0 no room */
void sym_write(void);                   /* s_val, s_flags, s_seg, s_def to the record */
void FASTCALL sym_name(unsigned char t);   /* token t's name to sname (a cheap local's with the scope) */
void sym_fix(void);                     /* after pass 1: the segments' bases added */
extern unsigned int scope;              /* the cheap locals' scope: +1 at each label */
extern unsigned int nsyms;

/* anonymous labels (sym.c) */
extern unsigned int nanon, anon_at;     /* defined in pass 1; the next one's index in this pass */
#define ANON_MAX 2047
void anon_def(void);
unsigned char FASTCALL anon_get(int rel);   /* the value to ev, es, ef */

/* ---- expressions (expr.c) */
extern s32 ev;
extern unsigned char es, ef;            /* segment (as a symbol's), flags: */
#define EF_UNK 1                        /* not known in this pass (a forward reference) */
#define EF_ZP  2                        /* address size zero page (< > ^) */
#define EF_UNDEF 4                      /* refers to an undefined symbol (final pass: already reported) */
#define EF_BAD 8                        /* a syntax error (reported): the statement is dropped, in every pass alike */
extern unsigned char tp;                /* the token being read */
unsigned char expr(void);               /* 0: an error (reported) */
unsigned char const_expr(void);         /* known now and a constant, else an error */
unsigned char zp_size(void);            /* the value just read: zero page addressing? */

/* ---- the assembler (core.c) */
extern unsigned char pass, final;       /* 1, 2 ...; the last pass */
extern u32 stmt;              /* statements so far in this pass */
extern unsigned char seg;               /* 1 CODE, 2 RODATA, 3 DATA, 4 BSS */
#define NSEG 4
extern unsigned int seg_off[NSEG + 1];  /* each segment's size so far */
extern unsigned int seg_base[NSEG + 1]; /* (after pass 1) its address */
extern unsigned char seg_org[NSEG + 1];
extern unsigned int seg_orgv[NSEG + 1], seg_orgat[NSEG + 1];
extern unsigned int load_addr, out_len, bss_len;
extern unsigned char again;             /* a value changed after it was read: another pass */
extern unsigned int lines_done;         /* source lines read in the last pass */
unsigned int cur_pc(void);
unsigned char assemble(const char *name);   /* 0 ok (nerr == 0) */
void FASTCALL emit(unsigned char b);
extern unsigned char cur_file;          /* the file of the line being assembled */
extern unsigned int cur_line;
extern void (*as_progress)(void);       /* called every 64 lines (the window's bar), or 0 */

/* the built-in symbols' image (sym.c fills the banks from it) */
extern unsigned char builtin_banks;     /* banks of the image */
void FASTCALL builtin_copy(unsigned char idx, unsigned char dst);  /* the platform's: image bank idx to bank dst */
unsigned char FASTCALL builtin_text(const char *name);  /* macros.inc: the text pool's file index, 255 none */

#endif
