# 5. The editor

*VeraBASIC* is the editor and the runtime in one program: you write a
program, check it, run it and come back to it without leaving. It opens
`.bas` files: a double click on one in the shell starts it, and File >
Open finds them with their long names. *VeraBASIC Run* stays for finished
programs: the program documents `vbasic.py build` makes.

## The window

The menu bar has seven menus: *VeraBASIC* (About), *File*, *Edit*,
*Search*, *Run*, *Ask* (AI help, below) and *Help*. Their items come in groups between dotted lines, each
with its key at the right (*Save as... Ctrl Shift S*). Under the bar the
title band names the program and its folder; an asterisk says it has
changes not saved. The text takes the window in 78 columns of 8 x 8
cards, with a scroll bar at the right: its arrows scroll a line, a click
above or below the thumb a page. The status bar at the bottom shows:

- at the left, the **syntax of the keyword at the cursor**
  (`PRINT [#h,] [expr ...]`), from the keyword table, as you type; a
  message instead when there is one (an error, *Saved*, *Not found*),
  until the next key;
- at the right, the state (*Ready*, *Modified*, *Error* or *Stopped*) and
  the cursor's line and column (`12:5`).

*Edit > Line numbers* puts a gutter of line numbers at the left.

## Colours

The X16's bitmap has one ink colour, so VeraBASIC colours a program with
the paper of its cards and bold letters:

| What | How |
|---|---|
| keywords (`{PRINT}`, `{FOR}`, `{END IF}` ...) | **bold** |
| strings | on yellow paper |
| comments (`{REM}`, `'`) | on the sidebar's paper |
| numbers, names, operators | plain |
| the line of an error | red paper, the whole line |
| the line a program was stopped at | the selection's blue |

A line's colours come from that line alone: strings and comments end at
the line's end. In dark mode (Preferences) the same colours are the dark
palette's. The Classic theme has no colour map: there the keywords are
still bold, and an error's line is found by the cursor and the status bar.

## Typing

**Return** starts a new line indented as the one before; after a line
that opens a block (`{FOR}`, `{WHILE}`, `{REPEAT}`, `{DO}`, `{IF}` ...
`{THEN}` at the line's end, `{SELECT CASE}`, `{CASE}`, `{SUB}`,
`{FUNCTION}`, `{TRY}`, `{CATCH}`, `{ELSE}`, `{DIALOG}`, `{MENU}`) by two
more. A word that closes a block (`{NEXT}`, `{WEND}`, `{UNTIL}`, `{LOOP}`,
`{END IF}`, `{ELSE}`, `{CASE}` ...) typed at the inner indentation moves
back by two when you press Return (`{END SELECT}` by four). **Tab** types
two blanks.

The keys are Veranda Edit's: the arrows, Home, End, PgUp, PgDn (with
Shift to select, with Ctrl by words and to the text's ends), Backspace,
Delete, Esc (no selection); the mouse places the cursor, a drag selects, a
double click selects a word, the wheel scrolls.

| Keys | |
|---|---|
| Ctrl+N, Ctrl+O, Ctrl+S, Ctrl+Shift+S, Ctrl+Q | New, Open, Save, Save as, Quit |
| Ctrl+Z, Ctrl+X, Ctrl+C, Ctrl+V, Ctrl+A | Undo, Cut, Copy, Paste, Select all |
| Ctrl+Shift+F | Format |
| Ctrl+F, F3, Ctrl+H, Ctrl+L | Find and replace, Find next, Replace and find next, Go to line |
| Ctrl+K, F8 | Check; the next error |
| Ctrl+R, Ctrl+C | Run; Stop (while the program runs) |
| F5 | the last program's output again |
| F9, F6, F7, F10, F11 | a breakpoint; Continue, Step, Step over, Step out ([Debugging](debugging.md)) |
| Ctrl+W, F12, Tab | a watch; the trace; the keys to the debugger's pane |
| F1 | help on the keyword at the cursor |

Cut, Copy and Paste use the Text Scrap, as Veranda Edit and geoWrite do,
so text moves between them.

## Files

*File > Open* and *Save as* are Veranda's Open and Save dialog: the
Documents folder first, folders, and names of up to 63 characters
(`Counting the birds at the feeder.bas`). A program is saved as plain
Latin-1 text with the line ends it had (LF for a new one), so any PC
editor reads it, and `vbasic.py` checks and runs it on the PC. Saving
writes a new file first and then replaces the old one.

The example programs are in `/DOCUMENTS/VeraBASIC Examples`.

## Check, Run, Stop

**Check** (*Run > Check*, Ctrl+K) tokenizes and prepares the program on
the X16, as the runtime will before running it: every line, every block,
every name. The first error goes red, the cursor goes to it and the status
bar says what it is (`Line 6: NEXT j does not match FOR i% in line 2`).
**F8** (*Search > Next error*) checks again and goes to the next error
after that line, until *No more errors after line 6*.

**Run** (Ctrl+R) checks the program, then runs it. The editor's screen is
kept in RAM banks and the program gets the screen: a console window for
`{PRINT}` and `{INPUT}`, or its own windows and menus. When the program
ends:

- at its `{END}` (or its last line), a console program's output stays on
  the screen until you press a key or click; a program of windows goes
  straight back;
- stopped by **Ctrl+C** (or *Run > Stop*), the editor comes back with the
  line it was at in blue (*Stopped in line 12*);
- stopped by an error, the editor comes back at its line, in red, with the
  error in the status bar (`Error 11: Division by zero (line 3)`) and,
  whole, in a pane at the right: the line, the procedure and the
  statement in canonical form ([Debugging](debugging.md));
- stopped at a breakpoint, a step or `{STOP}`, the program is kept: the
  editor shows its line and the debugger's pane, and Continue (F6) sends
  it on ([Debugging](debugging.md)).

The *Run* menu has the debugger's commands under these: *Continue*,
*Step*, *Step over*, *Step out*, *Breakpoint*, *Add a watch...*, *Trace
(TRON)* and *The trace*.

The editor's screen comes back as it was. **F5** (*Run > Output*) shows
the last program's console again.

The editor and the program are one application: Alt+Tab puts both aside,
with the program running or not, and brings them back as they were. (With
512 KB of RAM there are not banks enough for that: the switcher offers to
quit VeraBASIC instead. Save first; on a 2 MB machine it goes aside.)

## AI help: the Ask menu

The *Ask* menu has the program looked at by an AI model, through
**Veranda Ask**: Veranda Ask does the talking, with the sign-in or the
API key you set up there once (its Settings); VeraBASIC keeps no sign-in
of its own and does no network work.

- **Fix or change program...** sends the program (or only the lines
  selected). In Veranda Ask's field, under *What to change (optional)*,
  you may type what to change ("add Christmas music", "make it two
  players", up to 1,000 characters); left empty, Send asks only for it
  corrected. The answer's program takes the place of what was sent;
  **Edit > Undo** (Ctrl+Z) gives your program back.
- **Write a program...**: you type what the program should do in Veranda
  Ask's own field at the bottom of its window (up to 1,000 characters,
  wrapped; Send once something is there), or select the lines that
  describe it first. The program written goes in at the cursor, in place
  of the description when it was selected. Undo takes it out.
- **Explain the error**, after Check found an error, or a run stopped on
  one, or while a program is stopped at a breakpoint: what is wrong and
  how to fix it, shown as a help page (*Ask's answer*; Esc closes it).

Each item puts VeraBASIC aside and starts Veranda Ask, which shows the
whole message and sends **nothing before you click Send**; Esc or
*Cancel* goes back with no change. The answer streams into Veranda Ask's
window; **Use this** brings VeraBASIC back with it, *Try again* asks
again. Ask's own messages say what went wrong when the network, the
service or its usage limits refuse.

**Checked before it stays.** A program from *Fix or change program...* or *Write a
program...* is looked over first for what Check lets through but a run
refuses (a keyword used as a variable, such as `TASK$` in `LINE INPUT
"?"; TASK$`; a function VeraBASIC has not, such as `UCASE$(a$)`; `PRINT
USING`), then put in and Checked as Ctrl+K does ("Checking Ask's
program..."). If either finds an error in Ask's lines, the program is
taken out again and sent back to Veranda Ask with the error, the line
and the instruction to fix only that ("asking again (2 of 3)"); Veranda
Ask sends this one and uses its answer by itself, with no click. After
three answers with an error, a box says where it is and asks whether to
put the program in anyway.

**What is sent** to the service Veranda Ask uses, all in your message
(the part every service gives the model): what VeraBASIC is (a
fixed description made from VeraBASIC's own keyword table: the BASIC V2
core in a line, every other keyword with its exact syntax, the X16 ROM's
statements it has not with what to use instead, two example programs:
about 15 KB, so that the answer is VeraBASIC and not another BASIC), the
task, and the program (its name and lines); when Ask's program is sent
back, that program and its error. *Explain the error* also
sends the error's number, words, line and statement; at a breakpoint the
call stack, the watches and the variables with their values, as the
debugger's pane shows them; after `{TRON}`, the last lines run. *Write a
program...* sends only your description. Nothing else from the card goes.

A program of more than 8,192 characters is not sent: select a part and
*Fix or change program...* sends that; *Explain the error* sends the 8,192
characters around the error's line. Letters the editor's font has not
(Polish ones among them) come back as their plain letters (a for a with
an ogonek).
The answer is the model's: read it, and Check it, before you keep it.

AI help's code and that description are in
`/VERANDA/HELP/VBASICAI.BIN`, read into two RAM banks only while you use
the menu (given back while Check runs). Veranda Ask must be on the card,
signed in or with an API key; VeraBASIC says so when it is not.

## Format

*Edit > Format* (Ctrl+Shift+F) rewrites the program in its **canonical
form**: keywords in upper case, names spelt as where they first appear,
one blank between words and none inside parentheses or before `,` `;` `:`,
literals as you spelt them, comments and `{DATA}` as they are, each line's
indentation kept (rounded to an even number of blanks). It is what
`vbasic.py canon` gives on the PC (guarantee G2, `docs/vbasic/FORMAT.md`).
Format needs a program that checks without errors. Undo takes it back when
the program fits the undo log.

## Help

**F1** opens the help at the keyword under the cursor (compound keywords
too: F1 on `IF` after `END` is *END IF*); on any other word, the contents.
*Help > Contents*, *Index*, *Tutorial* and *Error messages* open those
pages. In the help viewer:

| Keys | |
|---|---|
| Up, Down, PgUp, PgDn; the scroll bar | scroll |
| Tab, Shift+Tab | the next link, the one before |
| Return, a click | follow the link |
| Backspace | the page before |
| F1 | the contents |
| Esc | back to the program |

The help files are in `/VERANDA/HELP`: `KEYWORDS.HLP` (every keyword and
constant: syntax, text, an example; made from the keyword table),
`TUTORIAL.HLP` (the tutorial), `ERRORS.HLP` (the error messages) and
`EDITOR.HLP` (this chapter and the next, *Debugging*). They are plain text that Veranda Edit reads
too.

## Memory

The editor and the runtime share main RAM: the editor's own part takes
the interpreter's place while you edit, and the two change places when
you check or run. A program run from the editor has 2,436 bytes of main
RAM for its names (about 300 names; under VeraBASIC Run and in an
application 3,052). The editor keeps the text in RAM banks (64 KB at most for a
program), two banks for undo, and while a program runs six banks for its
screen when there are banks to spare; otherwise it draws its window again
when you come back. At 512 KB a program can have about 16 KB of text
(Appendix C).
