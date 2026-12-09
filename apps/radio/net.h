/* net.h -- what Veranda Radio's main RAM part (main.c) and overlay 2
   (net.c) share. MIT licence (see LICENSE). */
#ifndef NET_H
#define NET_H
#define RATE    5952U           /* VERA's frame in hundredths of a hertz */
#define PREBUF  3072U           /* bytes in the ring before a stream starts */
#define OP_NONE  0
#define OP_FWQ   1              /* the firmware asked whether it is there */
#define OP_VCHIP 2              /* a song from the firmware */
#define OP_HTTP  3              /* a file fetched */
#define OP_FILE  4              /* a ZSM read from the card into the ring */
extern unsigned char buf[256];
extern unsigned char st_bank, list_bank, q_bank, mbank, mbanks, op, zrate, prebuf;
extern unsigned int st_off[], q_off[];
extern unsigned char net_bank;
unsigned int ring_used(void);
unsigned int ring_room(void);
void bput(unsigned char b, unsigned long off, const unsigned char *p, unsigned int n);
void ring_put(const unsigned char *p, unsigned int n);
unsigned int line_at(unsigned char b, unsigned int o);
unsigned char at_end(unsigned char b, unsigned int o);
unsigned int file_to_bank(const char *name, unsigned char b);
void mid_free(void);
unsigned char midi_go(void);
unsigned long read_banks(unsigned char fh, unsigned char b, unsigned long left);
extern unsigned char http_bank;
/* f called with bank mapped, the caller's put back (main.c) */
void far2(unsigned char bank, void (*f)(void));
/* overlay 3 (http.c) */
#define SK_MIDI 1
#define SK_ZSM  2
#define SK_LIST 3
void http_start_g(void);
void http_poll(void);
void fw_ask(void);
void fw_poll(void);
/* overlay 2's calls from overlay 3 */
void failed_msg(void);
void song_started_g(void);
void list_ready_g(void);
/* overlay 2's doors (main.c maps it) */
void o_tune(unsigned char s);
void o_next(signed char d);
void o_stop(void);
void o_poll(void);
unsigned char o_stations(void);
#endif
