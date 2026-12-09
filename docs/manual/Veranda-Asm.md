# Veranda Asm

Veranda Asm is a **65C02 assembler that runs on the X16**. It reads
assembly source in **ca65's syntax** (the cc65 suite's assembler), so the
same file also builds on a PC, and it writes a **Veranda program** (a
`.cvt` file, packed the way the SDK's `vpack.py` packs one) or a raw
**`.prg`** for BASIC. Veranda's routines, its zero page registers and
the X16's hardware registers are known by name: no include files are
needed on the card.

![Veranda Asm after assembling the example](img/asm.png)

## Start it

- Double-click **Veranda Asm** in `/VERANDA/APPS/Programming`.
- Double-click a `.S`, `.ASM` or `.INC` file: Veranda Asm opens with it
  as the source.

The example, **hello.s** (a window with a menu), is in
`/DOCUMENTS/Assembly Examples` with its header **hello.hdr** and its
icon **hello.icon**.

## The window

A toolbar: **Open**, **Edit**, **Assemble**, **Run** and the output kind
(**Output: .cvt** or **Output: .prg**; click it to switch). Below it:

| Row | Shows |
|---|---|
| Source | the source file |
| Output | what is written: a Veranda program or a raw .prg |
| Result | "No errors: N bytes at $0801", or the number of errors |
| Written | the file written and the header used, or "nothing" |
| Time | lines, passes, symbols and how long it took |

Then the **errors and warnings**, one a line: `file:line: message`. Every
error in the source is listed, not only the first (up to 127); Up, Down,
Page Up and Page Down scroll the list. Nothing is written while there
are errors.

| Menu | Items |
|---|---|
| Veranda Asm | About Veranda Asm..., Quit (Ctrl+Q) |
| File | Open source... (Ctrl+O), Edit source (Ctrl+E) |
| Build | Assemble (Ctrl+B, or Return), Assemble and run (Ctrl+R), Output: .cvt or .prg (Ctrl+T) |

## Writing and fixing: Veranda Asm with Veranda Edit

Veranda Asm has no editor of its own; it works beside
[Veranda Edit](Veranda-Edit.md):

1. **Edit** (Ctrl+E) opens the source in Veranda Edit.
2. Change it there and save (Ctrl+S).
3. Come back to Veranda Asm with **Alt+Tab** or its icon in the dock
   and press **Return**: it assembles again. The errors name the lines;
   Veranda Edit's Go to line takes you there.

If Veranda Edit is already open (in the dock), Edit puts Veranda Asm in
the dock too, so you move between the two with Alt+Tab. Otherwise Edit
starts Veranda Edit with the source and Veranda Asm closes; double-click
the source (or Veranda Asm) to come back.

## Run

**Run** (Ctrl+R) assembles, writes the program and asks the desktop to
start it; Veranda Asm waits in the dock, so when the program quits,
Alt+Tab brings it back. Run needs the output kind **.cvt**: a raw `.prg`
is for BASIC, not for Veranda.

## The output

- **.cvt**: a Veranda application, `<Name>.cvt` in the source's folder.
  Its name, class, version, icons and the rest come from a **header**:
  `<source>.hdr` beside the source (hello.s: `hello.hdr`), else
  `app.hdr` in that folder, else the defaults (the source's name, the
  generic icon, 640x480). The header is the one `vpack.py` reads (see
  the SDK's `tools/vpack.py`): `name`, `class`, `version`, `author`,
  `description`, `mode`, `api`, `icon` (a PBM picture), `icon3` (a
  colour icon in vicon's text form), `icon16` (a small icon; else it is
  made from the colour icon), `tile`, `documents`, `flags`. The program
  is loaded at $0801.
- **.prg**: the load address ($0801) and the bytes, for BASIC's `LOAD`
  and `RUN` (the source starts with the BASIC line that calls its code).

## The syntax

A subset of ca65's: a source that Veranda Asm assembles is meant to give
the same bytes with ca65 and ld65 (the SDK's `cfg/app.cfg`).

- **Instructions**: every 65C02 instruction and addressing mode, with
  BBR0-7, BBS0-7, RMB0-7, SMB0-7, STZ, TRB, TSB, BRA, PHX, PHY, PLX,
  PLY, WAI, STP; zero page chosen when the value is known to fit; `a:`
  and `z:` force absolute or zero page.
- **Labels**: `name:`, cheap locals `@name:` (between two normal
  labels), anonymous `:` with `:-`, `:+`, `:--`, `:++`.
- **Symbols**: `name = expr`, `name := expr`, `name .set expr` (a
  value that may change).
- **Expressions**: numbers `$FF`, `%1010`, `255`, `'A'`; `*` the
  program counter; `<` `>` `^` (low, high, bank byte), `.lobyte`,
  `.hibyte`, `.loword`, `.hiword`, `.bankbyte`; `+ - * / .mod & | ^ ~
  << >> .shl .shr`, comparisons, `&& || ! .and .or .not .xor`, with
  ca65's precedence and brackets; `.defined`, `.const`, `.blank`,
  `.strlen`, `.min`, `.max`, `.paramcount`, `.asize`.
- **Data**: `.byte` (`.byt`), `.word` (`.addr`), `.dbyt`, `.dword`,
  `.lobytes`, `.hibytes`, `.asciiz`, `.res`, `.incbin`.
- **Segments**: `.segment "CODE"`, `"RODATA"`, `"DATA"`, `"BSS"` (and
  `.code`, `.rodata`, `.data`, `.bss`), placed one after another from
  $0801 as `app.cfg` places them; `.org` and `.reloc`. No ZEROPAGE
  segment: name zero page addresses as constants (`ptr = $30`).
- **Files**: `.include` (from the source's folder; up to 16 files),
  `.incbin`.
- **Conditions**: `.if`, `.elseif`, `.else`, `.endif`, `.ifdef`,
  `.ifndef`, `.ifconst`, `.ifblank`, `.ifnblank`.
- **Macros**: `.macro name a, b` ... `.endmacro`, `.exitmacro`; `.repeat n, i` ... `.endrepeat`.
- **Messages**: `.error`, `.warning`, `.fatal`, `.out`.
- Accepted and ignored (they matter only to ld65 or listings):
  `.export`, `.import`, `.global`, `.setcpu`, `.pc02`, `.feature`,
  `.list`, `.smart`, `.debuginfo` and the like; `.assert` is accepted
  and not checked.

Not supported (an error names them): `.proc`, `.align`, `.define`,
`.local`, `.struct`, `.enum`, `.scope`, string functions beyond
`.strlen`, linking several object files, and the 6502X and 65816
instructions.

## Built in

- **Veranda's API** (the SDK's `veranda.inc`): every routine (`jsr
  PutString`, `jsr DoDlgBox` ...), the registers `r0`-`r15` (and
  `r0L`, `r0H` ...), the variables and the constants.
- **The X16's registers** (the SDK's `x16hw.inc`): VERA, the VIAs, the
  YM2151 and the rest.
- **The SDK's macros** (`macros.inc`): `LoadW`, `LoadB`, `MoveW`,
  `AddVW` and the others, when the source has `.include "macros.inc"`
  (a `macros.inc` beside the source is used instead).

`.include "veranda.inc"` and `.include "x16hw.inc"` are accepted and do
nothing more, so the same source builds with ca65.

## ASM.REQ: assembling for another program

A program can ask for an assembly: it writes
`/VERANDA/.SYSTEM/ASM.REQ`, lines ending in CR:

    ASMREQ 1
    file /DOCUMENTS/hello.s
    action assemble          (or: action run)
    back Veranda Edit        (optional)

and starts Veranda Asm (or asks the desktop to, with START.REQ).
Veranda Asm reads the file, deletes it, opens the source and assembles
it; `run` also starts the program.

## How fast

About 200 source lines a second on an 8 MHz X16: hello.s (150
lines, and the SDK's macros it uses) assembles in under two
seconds, a 2,000-line source in about 12 seconds.

## Limits

- The program: up to 40 KB, from $0801.
- Lines up to 100 characters; up to 16 source files; 127 messages.
- The symbols, the macros and the source text are kept in RAM banks, so
  a larger X16 holds larger programs.
