/* Veranda's character set (vrcs.h, DECISIONS V140): the nearest
   character when a font or the set lacks one (V503). cs_ascii: a byte of
   the set as ASCII, the letter without its mark, for a font with no
   glyphs of $A0-$FF (the system font, the UI font); cs_near: a Unicode
   character as the set's byte, else its letter without the mark (Latin-1
   Supplement and Latin Extended-A, U+00C0-U+017F), a typographic quote
   or dash as ASCII, else CS_BAD. Tables made by Python's unicodedata
   (NFKD's base letter; L for L with a stroke, D for D with a stroke, s
   for sharp s, A, O for the ligatures).

   In veranda.lib (its own object: only a program that calls one carries
   its 300 bytes), and as src/vrcsnear.c to compile into an overlay (a
   file of the program's that sets the overlay's pragmas and includes
   it). MIT licence (see LICENSE). */
#include <vrcs.h>

/* $A0-$FF of ISO-8859-16 */
static const char cs_asc[96] =
    " AaLE\"S?s?S\"Z-zZ??ClZ\"??zcs\"OoYzAAAAACACEEEEIIIIDNOOOOOSUUUUUETsaaaaacaceeeeiiiidnooooosuuuuuety";
/* U+00C0-U+017F */
static const char cs_lat[192] =
    "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty"
    "AaAaAaCcCcCcCcDdDdEeEeEeEeEeGgGgGgGgHhHhIiIiIiIiIiIiJjKkkLlLlLlL"
    "lLlNnNnNnnNnOoOoOoOoRrRrRrSsSsSsSsTtTtTtUuUuUuUuUuUuWwYyYZzZzZzs";

unsigned char __fastcall__ cs_ascii(unsigned char c)
{
    return c >= 0xA0 ? cs_asc[c - 0xA0] : c;
}

unsigned char __fastcall__ cs_near(unsigned int u)
{
    unsigned char c;
    if (u < 0x80)
        return (unsigned char)u;
    c = cs_byte(u);
    if (c)
        return c;
    if (u >= 0xC0 && u < 0x180)
        return cs_lat[u - 0xC0];
    if (u >= 0x2018 && u <= 0x201B)
        return '\'';
    if (u >= 0x201C && u <= 0x201F)
        return '"';
    if (u >= 0x2010 && u <= 0x2015)
        return '-';
    if (u == 0x2026)
        return '.';
    return CS_BAD;
}
