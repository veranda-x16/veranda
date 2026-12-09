#!/usr/bin/env python3
"""Gate shutdown (tools/gate_shutdown.sh, DECISIONS V380-V389): the
shell's scripts (SHELL.TST, tests/shell_script.py's records) of each run.

usage: shutdown_gate.py <run> <folder> [<extra name>...]

The folder is the top folder the shell lists (its files and the extra
names, as the emulator's console.txt); ShutApp.cvt (tests/shut_app.s:
work not saved, it puts itself aside) is double-clicked where a run needs
a program aside.

Runs (the box: Veranda > Shut down...; Return is OK with "Shut down the
computer?" chosen; S, R, B pick a choice):
  probe     nothing: the desktop, then the end (a dump)
  keys      nothing for 420 frames (Alt+F4 typed by the mouse-script
            emulator opens the box), the end
  cancel    the box, Esc, then the end (its screen the probe's)
  menu      the Veranda menu open, the end
  box       the box, the end with it open (light; boxdark: dark mode)
  unsaved   ShutApp aside; the box, Return: its own box, the end
  ucancel   the same, Esc there: nothing more happens, the end
  usave     the same, Return (Yes): ShutApp comes back and quits; the end
  off       ShutApp aside; the box, Return, No: Shutting down..., the
            power off (the emulator ends)
  uquit     (V644) ShutApp aside; Quit Veranda (the options menu): (V682)
            "Quit Veranda to BASIC?", Return (OK); ShutApp's box (the same
            question as the shut down's), Esc: the desktop stays, the end
  quitbox   (V682) Quit Veranda: the end with its box open
  qcancel   (V682) Quit Veranda, Esc on its box: the desktop stays, the end
  paint     (V500) Paint started; the mouse-script emulator draws a line
            in it and puts it aside (Alt+Tab); the box, Return: Paint's
            own box (its picture not saved), the end
  down      the box, Return, the end during "Shutting down..."
  safe      (the test kernel: no SMC) the box, Return: the safe screen
  restart   the box, R, Return: a reset; Veranda again (the card's top
            AUTOBOOT.X16), the end
  basic     (the test kernel) the box, B, Return: BASIC's hint, a dump
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import shell_script as ss  # noqa: E402

BW, BH = 304, 128               # shell/shut.s: the box, centred at 640 x 480
BL, BT = (640 - BW) // 2 & ~7, (480 - BH) // 2 & ~7


def icon_at(card, y=104):
    """the middle of a system icon at card, y of the box"""
    return BL + card * 8 + 24, BT + y + 8


def main():
    run, folder, extra = sys.argv[1], sys.argv[2], sys.argv[3:]
    dirs = [n for n in os.listdir(folder) if os.path.isdir(os.path.join(folder, n))]
    files = [n for n in os.listdir(folder) if not os.path.isdir(os.path.join(folder, n))]
    root = ss.listing(dirs, sorted(set(files + ['SHELL.TST', 'SHELL.STP'] + extra)))
    parts = []
    p = ss.Part()
    p.wait(20)
    if run in ('unsaved', 'ucancel', 'usave', 'off', 'paint', 'uquit'):
        p.dbl(*ss.cell(root.index('Paint.cvt' if run == 'paint' else 'ShutApp.cvt')))
        p.end(ss.END_STOP)
        parts.append(p)
        p = ss.Part()
        p.wait(30)
    if run == 'probe':
        p.wait(90)
    elif run == 'keys':
        p.wait(420)                         # (the mouse-script emulator's Alt+F4 at frame 400)
    elif run == 'menu':
        x = ss.MENU_X['geos']
        p.at(x, 7, 0, 4)
        p.at(x, 7, 1, 2)
        p.at(x, 40, 0, 60)                  # (released in it: it stays open)
    elif run == 'cancel':
        p.menu('geos', 'shutdown')
        p.wait(30)
        p.key(0x1B)                         # Esc
        p.wait(30)
    elif run in ('quitbox', 'qcancel'):
        p.menu('options', 'quit')
        p.wait(40)
        if run == 'qcancel':
            p.key(0x1B)                     # Esc: Cancel
            p.wait(30)
    elif run == 'uquit':
        p.menu('options', 'quit')
        p.wait(40)
        p.key(13)                           # (V682) "Quit Veranda to BASIC?": OK
        p.wait(40)
        p.key(0x1B)                         # Esc: Cancel, Veranda stays
        p.wait(30)
    elif run in ('box', 'boxdark'):
        p.menu('geos', 'shutdown')
        p.wait(40)
    else:
        p.menu('geos', 'shutdown')
        p.wait(30)
        if run == 'restart':
            p.key(ord('r'))
            p.wait(10)
        elif run == 'basic':
            p.key(ord('b'))
            p.wait(10)
        p.key(13)                           # OK
        p.wait(40)
        if run == 'ucancel':
            p.key(0x1B)
            p.wait(30)
        elif run == 'usave':
            p.key(13)                       # Yes: ShutApp comes back
            p.end(ss.END_STOP)
            parts.append(p)
            p = ss.Part()
            p.wait(30)
        elif run == 'off':
            p.click(*icon_at(2))            # No
            p.wait(600)
        elif run == 'down':
            p.wait(-30)                     # (during the box's moment)
            p.wait(15)
        elif run in ('safe', 'basic', 'restart'):
            p.wait(600)
    if run == 'restart':
        p.end(ss.END_STOP)
        parts.append(p)
        p = ss.Part()                       # (after the reset)
        p.wait(60)
    p.end(ss.END_DONE)
    parts.append(p)
    ss.write(os.path.join(folder, 'SHELL.TST'), parts)


if __name__ == '__main__':
    main()
