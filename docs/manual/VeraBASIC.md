# VeraBASIC

VeraBASIC is a **BASIC for Veranda**: a structured BASIC with Veranda's
windows, menus, dialog boxes, graphics, files with long names, sound and
the switcher. Programs are plain `.bas` text files.

VeraBASIC has **its own full manual**:
[the VeraBASIC manual](../vbasic/manual/README.md) (a tutorial, the
editor, the language, the reference). This page only tells you how to
start.

![The VeraBASIC editor](img/vbasic.png)

## The two programs

- **VeraBASIC** is the editor and the runtime in one: write a program,
  check it, run it. It colours the program, shows the syntax of the
  keyword at the cursor, and jumps to an error's line.
- **VeraBASIC Run** runs finished programs.

## Start it

- Double-click a `.bas` file: VeraBASIC opens it.
- Or double-click **VeraBASIC** in `/VERANDA/APPS/Programming`.

## The most important keys

| Key | Action |
|---|---|
| Ctrl+K | Check the program |
| F8 | the next error |
| Ctrl+R | Run |
| Ctrl+C | Stop a running program |
| F1 | help on the keyword at the cursor (on other words: the contents) |
| Ctrl+N, Ctrl+O, Ctrl+S, Ctrl+Q | New, Open, Save, Quit |

All keys are in the manual's chapter [The editor](../vbasic/manual/editor.md).

## Help on the X16

**F1** opens VeraBASIC's help viewer. The help files are in
`/VERANDA/HELP`: the keywords, the errors, the tutorial, the editor and
the manual's chapters. **Help > Contents > Manual** in the editor opens
the manual. `Reference card.pdf` in the same folder is a two-page
reference card to print on a PC.

![F1 on PRINT](img/vbasic-help.png)

In the help viewer: Up, Down, PgUp, PgDn and its scroll bar scroll; Tab and Shift+Tab
choose a link; Return (or a click) follows it; Backspace goes back; Esc
closes.

## AI help: the Ask menu

The **Ask** menu has an AI model look at your program, through
[Veranda Ask](Veranda-Ask.md) and the sign-in or API key you set up
there once:

- **Fix or change program...**: the program (or the lines selected)
  comes back fixed, or changed as typed in Ask ("add music"), in
  place of yours; Edit > Undo gives yours back.
- **Write a program...**: you type what it should do in Veranda Ask's
  field (or select the lines that say it); the program is put in at the
  cursor.
- **Explain the error**: after an error (from Check or a run) or at a
  breakpoint, what is wrong and how to fix it, as a help page.

VeraBASIC goes aside and Veranda Ask shows the whole message first:
nothing is sent before you click **Send**, and Esc goes back with no
change. A program Ask writes is Checked before it stays; one with an
error is sent back by itself to be fixed (three answers at most), then a
box asks whether to put it in anyway. What is sent: a fixed description of VeraBASIC, the task and
your program; for *Explain the error* also the error (its number, words,
line and statement) and, at a breakpoint, the call stack and the
variables with their values. *Write a program...* sends only your
description. A program of more than 8,192 characters is not sent (select
a part to fix). If Veranda Ask is not signed in, VeraBASIC says so: sign
in once in Veranda Ask. More in the manual's chapter
[The editor](../vbasic/manual/editor.md).

## Examples and applications

- `/DOCUMENTS/VeraBASIC Examples` has example programs (Notes, Dice,
  Address book, Tiles) and the tutorial's seven steps to *Bird Watch*.
- **File > Make application...** turns a program into an application of
  its own, with its own icon. **Bird Watch** in `/VERANDA/APPS/Programming` is one
  (it opens `Garden.brd` in `/DOCUMENTS`).

## Files

While saving, VeraBASIC writes `~VBASIC.TMP` first. If a save is cut
short, [Disk Tools](Disk-Tools.md) can find this file.
