/* Veranda Web: the failed fetch's panels' words and pictures (DECISIONS
   V465): data that chrome.c's panel copies into main RAM with BankCopy
   (overlay 5 has no room for them). In overlay 11 (marks.c's); the test
   build keeps them in its overlay 18 instead (overlay 11 holds its
   bookmarks' dump there): the same bytes, read from PT_BANK.

   MIT licence (see LICENSE). */
#include "web.h"
#ifdef WEB_TEST
#pragma rodata-name ("OVL18RO")
#else
#pragma rodata-name ("OVL11RO")
#endif

/* the words, 0 apart (chrome.c's PT_*) */
const char pt_text[] =
    "Not connected\0" " didn't answer\0" " stopped sending\0" " closed the connection\0"
    "Veranda Web needs the Wi-Fi modem (the card).\0" "Check its Wi-Fi (Term: AT+CONFIG), then try again.\0"
    "No network card was found.\0" "The Wi-Fi modem does not answer.\0"
    "No such host, the server refused, or no Wi-Fi.\0" "No answer in 15 seconds.\0"
    "Nothing came for 30 seconds.\0" "It closed before the page's end.\0"
    "The modem could not make the secure connection.\0" "What came is on the page.\0"
    "Address: \0" ", port \0" ", TLS\0"
    "Try again\0" "Open simplified\0" "Back\0" "Bookmarks\0" "Help";

typedef char pt_room[sizeof pt_text <= PT_TEXT ? 1 : -1];     /* (chrome.c copies PT_TEXT bytes) */

/* the pictures (mock.py's S16): wifi, screen, page */
const unsigned char pt_pics[3][32] = {
    { 0x00, 0x00, 0x00, 0x00, 0x0F, 0xE0, 0x30, 0x18, 0x47, 0xC4, 0x18, 0x30, 0x23, 0x88, 0x04, 0x40, 0x01, 0x00, 0x03, 0x80,
      0x01 },
    { 0x00, 0x00, 0x7F, 0xFE, 0x40, 0x02, 0x5E, 0x04, 0x40, 0x02, 0x5F, 0xE4, 0x40, 0x02, 0x5F, 0x84, 0x7F, 0xFE, 0x01, 0x80,
      0x07, 0xE0 },
    { 0x00, 0x00, 0x3F, 0xE0, 0x20, 0x30, 0x2F, 0x28, 0x20, 0x3C, 0x2F, 0xC4, 0x20, 0x04, 0x2F, 0xC4, 0x20, 0x04, 0x2F, 0x84,
      0x20, 0x04, 0x3F, 0xFC },
};
