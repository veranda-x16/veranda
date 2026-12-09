/* Pixel Editor: the files' reading and writing helpers, a copy in each
   overlay that includes it (file.c overlay 2, file2.c overlay 11).
   MIT licence (see LICENSE). */
static unsigned char wh, wn, werr;
static unsigned char rh;
static unsigned int rn, rp;
extern char cname[72];   /* (file.c's) */

/*---------------------------------------------------------------
  names
 ---------------------------------------------------------------*/
static unsigned char __fastcall__ lower(unsigned char c)
{
    return c >= 'A' && c <= 'Z' ? c + 32 : c;
}

/* the name's extension (after its last dot, lower case) is e */
static unsigned char __fastcall__ is_ext(const char *n, const char *e)
{
    const char *d = strrchr(n, '.');
    if (!d)
        return 0;
    for (++d; *d && *e; ++d, ++e)
        if (lower(*d) != *e)
            return 0;
    return !*d && !*e;
}

/* cname: the name without its extension, then s */
static void __fastcall__ companion(const char *n, const char *s)
{
    char *d;
    strcpy(cname, n);
    d = strrchr(cname, '.');
    if (d)
        *d = 0;
    strcat(cname, s);
}

/*---------------------------------------------------------------
  writing: TMPNAME through iobuf, then its name
 ---------------------------------------------------------------*/
static unsigned char w_open(void)
{
    wn = 0;
    werr = 0;
    wh = vr_fopen(TMPNAME, 'w');
    return wh ? 0 : (vr_ferr ? vr_ferr : DOS_ERROR);
}

static void __fastcall__ w_byte(unsigned char c)
{
    iobuf[wn] = c;
    if (++wn == 0 && !werr)
        werr = FWrite(wh, iobuf, 256);
}

static void __fastcall__ w_str(const char *s)
{
    while (*s)
        w_byte(*s++);
}

static unsigned char __fastcall__ w_end(const char *name)
{
    if (wn && !werr)
        werr = FWrite(wh, iobuf, wn);
    FClose(wh);
    if (werr) {
        FDelete(TMPNAME);
        return werr;
    }
    return commit(name);
}

static void w_hdr(void)
{
    if (hdr2) {
        w_byte(0);
        w_byte(0);
    }
}

/*---------------------------------------------------------------
  reading
 ---------------------------------------------------------------*/
static unsigned char __fastcall__ r_open(const char *name)
{
    rn = rp = 0;
    rh = vr_fopen(name, 'r');
    return rh;
}

static int r_byte(void)
{
    if (rp == rn) {
        rn = FRead(rh, iobuf, 256);
        rp = 0;
        if (!rn || rn > 256)
            return -1;
    }
    return iobuf[rp++];
}

/* a line into line (no CR, LF): its length, -1 at the end */
static int r_line(void)
{
    int c;
    unsigned char n = 0;
    for (;;) {
        c = r_byte();
        if (c < 0) {
            if (!n)
                return -1;
            break;
        }
        if (c == '\n')
            break;
        if (c != '\r' && n < sizeof line - 1)
            line[n++] = c;
    }
    line[n] = 0;
    return n;
}

/* the bytes of a file (0: none); the 2-byte header: when the size is 2
   more than a whole number of units */
static unsigned long __fastcall__ fsize(const char *name)
{
    unsigned long n = 0;
    unsigned int k;
    if (!r_open(name))
        return 0;
    while ((k = FRead(rh, iobuf, 256)) != 0 && k <= 256)
        n += k;
    FClose(rh);
    return n;
}

