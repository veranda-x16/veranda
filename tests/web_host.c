/* gate web (DECISIONS V341): apps/web/html.c built for the PC (cc, with
   tests/web_host/'s stand-ins for the kernel's and vrcs's headers), the
   page fed in packets of random sizes, its model dumped as the program's
   test build dumps it (tests/web_play.c), so tests/check_web.py can
   compare the tokenizer with tests/web_model.py on every sample before
   the emulator's run (and fast: CNN's 644 KB in a moment). Built with
   apps/web's html.c, model.c, tags.c and ent.c; main.c's doors here.

   usage: web_host <page> <charset number, 255 none> <plain 0/1> <seed> > dump

   MIT licence (see LICENSE). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define __fastcall__
#include "../apps/web/web.h"

char cur[URLMAX], hurl[URLMAX], rel[URLMAX], title[TITLEMAX], line[200], ename[12];
unsigned char ob[256], ln[256];
unsigned char doc_full, doc_done;
unsigned int doc_len, doc_links;
unsigned char doc_forms;
static unsigned char page[65536];
static unsigned char heap[1 << 22];
static unsigned long heapn;
static unsigned long loff[LINKMAX];
static unsigned char lkind[LINKMAX];

/* ISO-8859-16's upper half ($A0-$FF) as code points */
static const unsigned int l16[96] = {
    0x00A0, 0x0104, 0x0105, 0x0141, 0x20AC, 0x201E, 0x0160, 0x00A7, 0x0161, 0x00A9, 0x0218, 0x00AB, 0x0179, 0x00AD, 0x017A, 0x017B,
    0x00B0, 0x00B1, 0x010C, 0x0142, 0x017D, 0x201D, 0x00B6, 0x00B7, 0x017E, 0x010D, 0x0219, 0x00BB, 0x0152, 0x0153, 0x0178, 0x017C,
    0x00C0, 0x00C1, 0x00C2, 0x0102, 0x00C4, 0x0106, 0x00C6, 0x00C7, 0x00C8, 0x00C9, 0x00CA, 0x00CB, 0x00CC, 0x00CD, 0x00CE, 0x00CF,
    0x0110, 0x0143, 0x00D2, 0x00D3, 0x00D4, 0x0150, 0x00D6, 0x015A, 0x0170, 0x00D9, 0x00DA, 0x00DB, 0x00DC, 0x0118, 0x021A, 0x00DF,
    0x00E0, 0x00E1, 0x00E2, 0x0103, 0x00E4, 0x0107, 0x00E6, 0x00E7, 0x00E8, 0x00E9, 0x00EA, 0x00EB, 0x00EC, 0x00ED, 0x00EE, 0x00EF,
    0x0111, 0x0144, 0x00F2, 0x00F3, 0x00F4, 0x0151, 0x00F6, 0x015B, 0x0171, 0x00F9, 0x00FA, 0x00FB, 0x00FC, 0x0119, 0x021B, 0x00FF,
};

unsigned char cs_byte(unsigned int u)
{
    unsigned char i;
    if (u < 0x80)
        return u;
    for (i = 0; i < 96; ++i)
        if (l16[i] == u)
            return 0xA0 + i;
    return 0;
}

void __fastcall__ doc_put(const unsigned char *b, unsigned char n)
{
    memcpy(page + doc_len, b, n);
    doc_len += n;
}

unsigned long __fastcall__ heap_add(const char *s, unsigned int n)
{
    unsigned long o = heapn;
    heap[heapn] = n & 255;
    heap[heapn + 1] = n >> 8;
    memcpy(heap + heapn + 2, s, n);
    heapn += n + 2;
    return o;
}

unsigned char __fastcall__ link_add(unsigned long o, unsigned char kind)
{
    if (doc_links >= LINKMAX)
        return 0;
    loff[doc_links] = o;
    lkind[doc_links++] = kind;
    return 1;
}

unsigned int __fastcall__ ent_find_o(unsigned char n);
unsigned char __fastcall__ cs_find_o(char *s);
unsigned int __fastcall__ ent_find(unsigned char n) { return ent_find_o(n); }
unsigned char __fastcall__ cs_find(char *s) { return cs_find_o(s); }
unsigned char tag_find_o(void);
void start_tag_o(void);
void end_tag_o(void);
unsigned char tag_find(void) { return tag_find_o(); }
void start_tag(void) { start_tag_o(); }
void end_tag(void) { end_tag_o(); }

static void w16(unsigned int v)
{
    putchar(v & 255);
    putchar(v >> 8);
}

int main(int argc, char **argv)
{
    FILE *f;
    static unsigned char in[1 << 20];
    size_t n, i, k;
    unsigned long o;
    unsigned char *b;
    if (argc < 5)
        return 2;
    f = fopen(argv[1], "rb");
    if (!f)
        return 2;
    n = fread(in, 1, sizeof in, f);
    fclose(f);
    h_cs = atoi(argv[2]);
    h_csfixed = h_cs != 255;
    if (!h_csfixed)
        h_cs = CS_W1252;
    h_plain = atoi(argv[3]);
    srand(atoi(argv[4]));
    html_start_o();
    for (i = 0; i < n; i += k) {
        k = 1 + rand() % 600;               /* (packets of 1 to 600 bytes) */
        if (k > n - i)
            k = n - i;
        html_feed_o(in + i, k);
    }
    html_end_o();
    fwrite("VWM1", 1, 4, stdout);
    putchar(h_cs);
    putchar(doc_full);
    putchar(strlen(title));
    fwrite(title, 1, strlen(title), stdout);
    if (h_base == 0xFFFFFFUL)
        w16(0xFFFF);
    else {
        b = heap + h_base;
        w16(b[0] | b[1] << 8);
        fwrite(b + 2, 1, b[0] | b[1] << 8, stdout);
    }
    w16(doc_links);
    for (i = 0; i < doc_links; ++i) {
        o = loff[i];
        b = heap + o;
        putchar(lkind[i]);
        w16(b[0] | b[1] << 8);
        fwrite(b + 2, 1, b[0] | b[1] << 8, stdout);
    }
    w16(doc_len);
    fwrite(page, 1, doc_len, stdout);
    return 0;
}
