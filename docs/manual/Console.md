# Veranda Console

**Veranda Console** is a command line in a window. Type a line of BASIC
and it runs at once; type a command and it works on your files, with the
MS-DOS names (DIR, CD, COPY ...) or with the X16's own DOS command
(`DOS"$"`, `@CD:name` ...).

![Veranda Console: DIR at the prompt](img/console.png)

## Start it

- Double-click **Veranda Console** in `/VERANDA/APPS/Programming`.
- Or double-click a `.BAT` file (a script): the console starts and runs it.

The console starts in `/DOCUMENTS`. The prompt shows the folder you are
in:

    /DOCUMENTS> _

## BASIC at once

The BASIC of the console is **VeraBASIC**, Veranda's structured BASIC
with Veranda's extensions (windows, menus, graphics, files with long
names, sound). Its manual is [VeraBASIC](VeraBASIC.md). It is not the
X16's ROM BASIC: for that one, choose **Options > BASIC (keep Veranda)**
on the desktop (see [BASIC and back](BASIC-and-back.md)).

A line that is not a command runs at once, as at the X16's `READY.`
prompt:

    /DOCUMENTS> PRINT 2+2
     4
    /DOCUMENTS> A$="Veranda": B=7
    /DOCUMENTS> PRINT A$; B*6
    Veranda 42
    /DOCUMENTS> FOR I=1 TO 5: PRINT I;: NEXT
     1  2  3  4  5

- **Variables stay** from one line to the next: numbers and strings.
  Arrays (`DIM`) last for one line or one `RUN`.
- A loop or a block must fit on its line (`FOR ... : NEXT`, a one-line
  `IF ... THEN ... ELSE`).
- **Ctrl+C** stops a line or a program that runs (`Stopped`).
- `INPUT` asks in the console, as in a program.
- A line that opens windows or draws (`WINDOW`, `LINE` ...) shows them;
  the console comes back when it ends.

### A program in memory

A line that starts with a number is stored in the program, as on the
X16:

    /DOCUMENTS> 10 FOR I=1 TO 3
    /DOCUMENTS> 20 PRINT "LINE";I
    /DOCUMENTS> 30 NEXT
    /DOCUMENTS> RUN
    LINE 1
    LINE 2
    LINE 3

| Command | What it does |
|---|---|
| `10 PRINT X` | stores line 10 (a line of that number is replaced) |
| `10` | deletes line 10 |
| `LIST` | the program; `LIST 100`, `LIST 100-200`, `LIST -50`, `LIST 300-` |
| `RUN` | runs it, its variables cleared first; `RUN 100` from line 100 |
| `RUN "name"` | loads a `.bas` program and runs it |
| `NEW` | clears the program and the variables |
| `CLR` | clears the variables only |
| `LOAD "name"` | a `.bas` text file becomes the program (`.bas` may be left out) |
| `SAVE "name"` | the program to a `.bas` file (VeraBASIC opens it too) |

A program's variables are there after it ends (`PRINT` them), and a
line typed afterwards can call its `SUB`s and `FUNCTION`s or `GOTO` one
of its lines. `LOAD "name",8` and `SAVE "name",8` work too: the `,8` is
left out. A program saved by the X16's BASIC (a tokenized `.PRG`) is not
a `.bas`: type its name to run it (below).

## Commands for files

Both styles work, side by side.

| MS-DOS style | X16 style | What it does |
|---|---|---|
| `DIR` | `DOS"$"` or `@$` | the files and folders |
| `DIR *.BAS /W` | `DOS"$:*.BAS"` | only those, `/W` only the names |
| `CD folder` | `DOS"CD:folder"`, `@CD:folder` | another folder (`CD ..` up, `CD /` the top) |
| `CD` | | shows the folder |
| `MD name` | `DOS"MD:name"` | a new folder |
| `RD name` | `DOS"RD:name"` | removes an empty folder |
| `COPY from to` | `DOS"C:new=old"` | copies a file, to a new name or into a folder |
| `DEL name` | `DOS"S:name"` | deletes (`DEL *.TMP` many; `DEL *.*` asks first) |
| `REN old new` | `DOS"R:new=old"` | renames a file |
| `TYPE name` | | shows a text file (UTF-8 too) |
| `MORE name` | | a screen at a time: Space, Return a line, Q stops |
| | `DOS"I"` | initialises the drive |
| | `DOS` or `@` | the drive's status, as `00, OK,00,00` |

`CHDIR`, `MKDIR`, `RMDIR`, `ERASE` and `RENAME` are the same as `CD`,
`MD`, `RD`, `DEL` and `REN`; `TYPE name | MORE` is `MORE name`.

- **Long names** are the card's own names, up to 63 characters, as the
  desktop shows them; a Veranda program is its `.cvt` file. Put a name
  with blanks in quotes: `TYPE "Letter to Anna.txt"`. Commands with one
  name (`CD`, `MD`, `TYPE`, `LOAD` ...) also take it without quotes.
- `*` stands for any characters and `?` for one, in the last part of a
  name, upper or lower case alike: `DIR *.txt`, `COPY *.BAS Backup`.
- A name may have a folder: `TYPE /DOCUMENTS/Notes/todo.txt`,
  `COPY ../hello.txt .`.

## The console's own commands

| Command | What it does |
|---|---|
| `CLS` | a clear screen (Ctrl+L); what was there stays in the scrollback |
| `VER` | the versions |
| `MEM` | the RAM banks for programs and free, the console's, main RAM for a program's names |
| `DATE`, `TIME` | the date and time; `DATE 2026-11-29`, `TIME 14:05` set the X16's clock |
| `ECHO text` | shows the text (in a script, `ECHO OFF` hides its lines) |
| `HELP`, `HELP DIR` | the commands; one command's page |
| `EXIT` | back to the desktop (Ctrl+Q, Console > Quit) |

## Running programs by their names

Type a file's name (or leave its ending out) and it starts, as a double
click on the desktop would start it:

- **An X16 program** (`GAME` or `GAME.PRG`): the console asks first, then
  BASIC runs it, as the desktop does (see [BASIC and back](BASIC-and-back.md)).
  The console closes: the desktop comes back when the program ends.
- **A VeraBASIC program** (`Notes.bas`): it is loaded and runs here.
- **A script** (`Backup.BAT`): its lines are typed one after the other.
- **A Veranda program** (`Veranda Edit`): the desktop starts it, and the
  console waits in the dock: Alt+Tab, or its button in the dock, brings
  it back as it was.
- **A document** (`Letter.txt`, a picture): the program that opens it
  starts with it, as from the desktop; the console closes.

### Scripts

A script is a text file whose name ends in `.BAT`, one command or BASIC
line a line. Type its name to run it. `AUTOEXEC.BAT` in `/DOCUMENTS`, if
there is one, runs when the console starts.

    ECHO OFF
    CD /DOCUMENTS
    DIR *.bas
    PRINT "Ready for today, "; DATE$

## How a line is read

The console looks at a line in this order:

1. a number first: a program line;
2. `@` or `DOS`: the X16's DOS command;
3. a command's name (above), unless `=` or `(` follows it (`DIR = 3` is
   BASIC: a variable named DIR), and `COPY` with a number after it is
   VeraBASIC's own `COPY` of the screen;
4. the name of a file in the folder: it starts (above);
5. anything else is BASIC.

## Keys

| Key | Action |
|---|---|
| Left, Right, Home, End | move in the line (Ctrl+A, Ctrl+E too) |
| Backspace, Delete | delete |
| Esc | clears the line (Ctrl+U too) |
| Up, Down | the lines typed before (the last 32) |
| Tab | completes a file's or folder's name; twice lists the names that fit |
| PgUp, PgDn, the wheel | what scrolled away (the last 104 lines); End goes back |
| Ctrl+C | stops a program; with rows selected, copies them; else drops the line |
| Ctrl+V | pastes: each line of the clipboard is typed, with Return |
| Ctrl+L | clears the screen |
| Ctrl+R | `RUN` |
| F1 | `HELP` |
| Ctrl+Q | quits |

Polish letters (right Alt with the Polish keyboard in Preferences) are
typed, shown and kept, in the line, in BASIC strings and in `TYPE`.

**Copy:** click a row, or drag over rows, then **Edit > Copy** (Ctrl+C):
the rows go to Veranda's clipboard as text. **Edit > Paste** (Ctrl+V)
types the clipboard's text into the console.

## Things to know

- The window fills the screen, as VeraBASIC's console does.
- Alt+Tab sets the console aside like other programs, with its screen,
  its line, its program and its variables.
- The console keeps the last 104 lines that scrolled away and the last
  32 lines typed while it runs; they are not saved when it quits.
- A line of BASIC takes a moment more than a command: VeraBASIC reads and
  prepares it (and the program in memory) before it runs.
