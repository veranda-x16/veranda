/* Veranda Assembler's core on the PC (gcc): the gate's way to run the
   same C as the X16 program beside ca65 (tools/gate_asm.sh).

   usage: asmhost [-b builtin] [-m macros.inc] [-o out.bin] [-q] [-p first.s] src.s

   -b: mkbuiltin.py's output (builtin.1, .2 ... are read); -m: the text
   for .include "macros.inc" when the source's folder has none; -o: the
   output (CODE, RODATA, DATA as ld65 with cfg/app.cfg writes it). The
   errors as "file:line: error: text". Exit 0, or 1 on errors.

   MIT licence (see LICENSE). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "as.h"

unsigned char hmem[256][8192];
unsigned char hcur;
unsigned char bank_dir;
unsigned char builtin_banks;
static unsigned char *bimg[8];
static unsigned int blen[8];
static const char *macros_path;
static FILE *ib;

void FASTCALL builtin_copy(unsigned char idx, unsigned char dst)
{
    memset(hmem[dst], 0, 8192);
    memcpy(hmem[dst], bimg[idx], blen[idx]);
}

static unsigned char load(const char *path, const char *name)
{
    FILE *f = fopen(path, "rb");
    unsigned char i;
    static unsigned char buf[4096];
    size_t n;
    if (!f) {
        io_msg = "File not found";
        return 255;
    }
    i = file_new(name);
    if (i == 255) {
        fclose(f);
        return 255;
    }
    while ((n = fread(buf, 1, sizeof buf, f)) > 0)
        if (!tp_block(buf, (unsigned int)n)) {
            fclose(f);
            io_msg = "Out of memory for the source";
            return 255;
        }
    fclose(f);
    if (!tp_put(0)) {
        io_msg = "Out of memory for the source";
        return 255;
    }
    return i;
}

unsigned char FASTCALL file_load(const char *name)
{
    return load(name, name);
}

unsigned char FASTCALL builtin_text(const char *name)
{
    if (!macros_path) {
        io_msg = "File not found";
        return 255;
    }
    return load(macros_path, name);
}

unsigned char FASTCALL incbin_open(const char *name)
{
    ib = fopen(name, "rb");
    io_msg = "File not found";
    return ib != 0;
}

int incbin_byte(void)
{
    int c = fgetc(ib);
    return c == EOF ? -1 : c;
}

void incbin_close(void)
{
    fclose(ib);
}

int main(int argc, char **argv)
{
    const char *out = 0, *bpath = 0, *src = 0, *pre = 0;
    int i, quiet = 0;
    unsigned int k, n;
    FILE *f;
    for (i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "-b") && i + 1 < argc)
            bpath = argv[++i];
        else if (!strcmp(argv[i], "-m") && i + 1 < argc)
            macros_path = argv[++i];
        else if (!strcmp(argv[i], "-o") && i + 1 < argc)
            out = argv[++i];
        else if (!strcmp(argv[i], "-q"))
            quiet = 1;
        else if (!strcmp(argv[i], "-p") && i + 1 < argc)
            pre = argv[++i];
        else
            src = argv[i];
    }
    if (!src) {
        fprintf(stderr, "usage: asmhost [-b builtin] [-m macros.inc] [-o out.bin] [-q] [-p first.s] src.s\n");
        return 2;
    }
    if (bpath) {
        char p[512];
        for (builtin_banks = 0; builtin_banks < 8; ++builtin_banks) {
            snprintf(p, sizeof p, "%s.%d", bpath, builtin_banks + 1);
            if (!(f = fopen(p, "rb")))
                break;
            bimg[builtin_banks] = malloc(8192);
            blen[builtin_banks] = (unsigned int)fread(bimg[builtin_banks], 1, 8192, f);
            fclose(f);
        }
    }
    if (!builtin_banks) {
        /* no built-in symbols: an empty table */
        static unsigned char empty[0xC40];
        empty[0xC00] = 1;
        empty[0xC01] = 0x40;
        empty[0xC02] = 0xAC;
        bimg[0] = empty;
        blen[0] = sizeof empty;
        builtin_banks = 1;
    }
    if (pre) {
        /* (-p: another source assembled first, as the X16 program does
           one after another: nothing of it may change the next) */
        mem_init(1, 254);
        assemble(pre);
    }
    mem_init(1, 254);
    assemble(src);
    n = msg_count();
    for (k = 0; k < n; ++k) {
        unsigned char *e = hmem[b_err] + k * ERR_SIZE;
        if (e[0] == 255)
            fprintf(stderr, "%s: %s: %s\n", src, e[3] ? "warning" : "error", (char *)e + 4);
        else
            fprintf(stderr, "%s:%u: %s: %s\n", fname[e[0]], e[1] | e[2] << 8, e[3] ? "warning" : "error",
                    (char *)e + 4);
    }
    if (!quiet)
        fprintf(stderr, "asmhost: %u lines, %u errors, %u bytes at $%04X, BSS %u, %u passes, %u symbols\n",
                lines_done, nerr, out_len, load_addr, bss_len, pass > 4 ? 4 : pass, nsyms);
    if (nerr)
        return 1;
    if (out) {
        f = fopen(out, "wb");
        for (k = 0; k < out_len; ++k)
            fputc(hmem[b_out + (k >> 13)][k & 0x1FFF], f);
        fclose(f);
    }
    return 0;
}
