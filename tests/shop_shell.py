#!/usr/bin/env python3
"""Gate shop (DECISIONS V489): the desktop's script for the Apps folder
after an install (tests/shell_script.py's parts, SHELL.TST).

    shop_shell.py <card>

The shell's first start: the Apps place, a double click on Veranda Shop
(its test build installs a program and quits to the desktop). Its second
start: the Apps place again, View > by name (the list on the console:
SHELL ROW ...), then the end (SHELL DONE, the screen dumped).

MIT licence (see LICENSE)."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import shell_script as ss  # noqa: E402


def main():
    d = sys.argv[1]
    apps = ['..'] + ss.listing([], [n for n in os.listdir(os.path.join(d, 'VERANDA', 'APPS'))
                                    if n.lower().endswith('.cvt')])
    p1 = ss.Part()
    p1.wait(30)
    p1.click(*ss.place(1))
    p1.wait(60)
    p1.dbl(*ss.cell(apps.index('Veranda Shop.cvt')))
    p1.end(ss.END_STOP)
    p2 = ss.Part()
    p2.wait(30)
    p2.click(*ss.place(1))
    p2.wait(60)
    p2.menu('view', 'name')
    p2.wait(60)
    p2.end(ss.END_DONE)
    ss.write(os.path.join(d, 'SHELL.TST'), [p1, p2])


if __name__ == '__main__':
    main()
