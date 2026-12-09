/* Veranda SDK: busy feedback (lib/veranda.lib; DECISIONS V522).

   The busy pointer: Veranda shows it by itself (Look 3's hourglass)
   while the main loop has not run for a third of a second: a file loaded
   or saved in one go, a long computation. A program that waits for the
   network from its main loop (appMain, a process) keeps the main loop
   running, so it says so itself:
       vr_busy(1);   ... the request sent, the answer awaited ...
       vr_busy(0);   (the shape it had before: the arrow, the I-beam)

   The progress box: one shared box for long work, a bold line and a bar
   under it, centred on the screen (a dialog box: what it covers comes back
   when it closes, in every look and video mode):
       static unsigned char save_all(void)
       {
           ... vr_progress_set(done, total); ...    (as it goes; optional)
           return err;
       }
       err = vr_progress("Saving Garden.vpt", save_all);
   vr_progress draws the box, calls work, closes the box when work
   returns, plays SND_DONE (DECISIONS V533: heard in the Robot sound
   scheme) and returns what work returned. work must not open a dialog box
   or a menu (report an error after vr_progress returns); it may be in a
   banked overlay (the bank mapped at the call is mapped for it). Without
   a vr_progress_set the bar stays empty and the busy pointer turns:
   still the box tells what happens. vr_progress_set(done, total): the bar
   filled done / total (any unit: bytes, rows, blocks); it only grows.

   vr_busy is its own object (vrbusy.s), the progress box another
   (vrprog.s, 429 bytes: src/vrprog.s puts it into an overlay of the
   program's, -D VRPROG_OVL=n): a program carries only what it calls. */
#ifndef VRPROG_H
#define VRPROG_H

void __fastcall__ vr_busy(unsigned char on);

unsigned char __fastcall__ vr_progress(const char *head, unsigned char (*work)(void));
void __fastcall__ vr_progress_set(unsigned int done, unsigned int total);

#endif
