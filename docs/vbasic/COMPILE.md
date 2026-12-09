# VeraBASIC: compiled programs

A compiled program is a program document (or a made application) with a
fifth record: native 6502 code for the program's statements, made on the
PC by `tools/vbcomp.py` (`vbasic.py compile`, `vbasic.py app --compiled`)
and run by VeraBASIC Run (`apps/vbasic/vbnat.s`) in place of the
interpreter where it can (docs/DECISIONS.md V760-V769). The program's four
records are unchanged, so a compiled program also runs on a VeraBASIC Run
of before (it ignores record 4) and `vbasic.py list` reads it back to
source.

## 1. The model

Every statement has a **place**: the offset of its first token in
record 1. The code of a place does what the interpreter does from that
place, in one of two ways:

- **natively**: assignments of an integer expression to an integer
  variable (global or a procedure's integer local, not `BYREF`);
  `IF ... THEN` / `IF ... GOTO` with an integer condition, `ELSEIF`,
  `ELSE`, `END IF`; `GOTO`; `WHILE`/`WEND`; `REPEAT`/`UNTIL`;
  `DO`/`LOOP` with or without `WHILE`/`UNTIL`; `NEXT` of a `FOR` whose loop
  is in the interpreter's NEXT cache; and the statements with no code
  (`REM`, comments, `DATA`, `LOCAL`, `SHARED`, `DEFINT`, labels). The
  integer operators: `+ - * \ MOD AND OR XOR NOT`, unary minus, the six
  comparisons, integer constants and built-in constants;
- **handed to the interpreter**: every other statement (`PRINT`, `FOR`,
  `GOSUB`, `CALL`, procedures, strings, floats, arrays, graphics, files,
  ...). The code is `jsr c_interp` and 11 bytes of data (the statement's
  place, where the interpreter is likely to go next); Run's `c_interp`
  sets the interpreter's `ip` there and runs that one statement as it
  always does.

After an interpreted statement the interpreter goes on at its `next` as
ever. Its look at the next statement (the hook: `stmt`'s first
instruction, `bit c_stmt`, patched to `jmp c_stmt` while native code is
loaded) finds that place's native code: the place the stub named, its
second guess, an 8-entry cache, then the code bank's map (a binary
search). Code found that is itself a stub goes straight to the
interpreter. A place with no native code (inside a one-line `IF`'s `THEN`
part, after an error's `RESUME` into the middle of a line) is
interpreted.

So everything the interpreter keeps is kept as ever: the BASIC stack's
frames hold token places, the variables are the same cells, `FOR`,
`GOSUB`, `RETURN`, procedures, events and handlers, `TRY`, `ON ERROR`,
`RESUME`, put aside and the switcher work unchanged, and the code after
them is native again.

**No side effects before the store.** A native statement evaluates in
registers and 24 bytes of temporaries and stores once, at its end. On
anything out of the ordinary (an integer overflow, which the interpreter
turns into a float; a division by zero, error 11; `-32768 \ -1`; a
`WHILE` or `DO WHILE` whose loop ends; a `NEXT` the NEXT cache does not
hold) it jumps to its own stub, and the interpreter runs the statement
from its start: the result, or the error and its line, are exactly the
interpreter's.

## 2. Errors, STOP, END, line numbers, the debugger

- **Run-time errors** happen only in interpreted statements (native
  ones hand over first), so the error number, the line, `ERR`, `ERL`,
  `TRY`/`CATCH`, `ON ERROR GOTO` and `RESUME` are the interpreter's.
- **`STOP`, `END`**: interpreted. A native jump past the program's last
  line goes to the interpreter at the end, which ends as ever.
- **Ctrl+C and the slice**: each native statement counts down the
  interpreter's 32-statement count; at 0 it asks whether the 8 ms slice
  is over and, if so, gives the slice back with `ip` at that statement.
  Events, Ctrl+C and the switcher are seen there. *Stopped in line*
  names the statement the program had reached, which may be the one
  after the statement the interpreter would have named.
- **Not compiled**: a program with no native assignment, test or
  `NEXT` gets an empty record 4 (every statement would only pay the
  hook's look) and runs interpreted.
- **The debugger is off** in compiled code: breakpoints, Step and the
  variables pane are the editor's, which runs the source interpreted.
  A program that uses `TRON` is not compiled (record 4 is left empty,
  the report says so).
- **Line numbers** in `GOTO`, `IF ... THEN 300` and labels are resolved
  when compiling; `GOSUB`, `RESTORE` and `ON ... GOTO` are interpreted.

## 3. Record 4

The code's banks, one after the other: 8,192 bytes each, the last one
shorter; 8 banks at most. Each bank, at `$A000` when mapped:

| Address | Bytes | |
|---|---|---|
| `$A000` | 3 | `jmp` its relocation routine (Run calls it once, r0 = the cells' base, r1 = the runtime's table) |
| `$A003` | 3 | `jmp` its map's lookup (an offset in r0 -> the native address in a/x, carry set if found) |
| `$A006` | 24 | the jump table: 8 entries of `jmp` (3 bytes), filled from the runtime's table |
| `$A030` | 4 | the map's address, its entries |
| `$A034` | 4 | the relocations' address, their number |
| `$A038` | 24 | temporaries |
| `$A050` | 48 | bank 0: the header; other banks: 0 |
| `$A080` | | the shared routines (relocation, lookup, multiply, divide), the code, the map, the relocations |

**The header** (bank 0, `$A050`):

| Offset | Bytes | |
|---|---|---|
| 0 | 4 | `VBNC` |
| 4 | 1 | the form (1); Run refuses a later one and interprets |
| 5 | 1 | the runtime entries used (8 at most) |
| 6 | 1 | banks |
| 7 | 1 | 0 |
| 8 | 2 | the size of record 1 it was compiled for |
| 10 | 2 | the size of record 0 |
| 12 | 4 | 0 |
| 16 | 16 | each bank's first place (2 bytes; `$FFFF`: none) |
| 32 | 16 | 0 |

**The map**: 4 bytes an entry, by offset: the place's offset in
record 1 (2), the native address (2). **A relocation**: 2 bytes,
`kind << 13 | address - $A000`; kind 0 adds the cells' base to the word
there (a global variable's cell is `base + 8 * symbol`), kind 1 sets it
to entry `value` of the runtime's table.

**A native jump** to another bank: `lda #lo`, `ldx #hi`, `jmp` entry 2,
the word being `bank << 13 | address - $A000`.

## 4. The runtime's entries (the ABI)

The jump table's order is fixed; a later Run may add entries after these
(header byte 5 says how many a program uses):

| # | Entry | |
|---|---|---|
| 0 | `c_interp` | interpret the statement whose data follows the `jsr` |
| 1 | `c_pro` | the slice's end: x/y the place's address, a its bank |
| 2 | `c_farnat` | a native jump to another bank (a/x) |
| 3 | `c_goto` | the interpreter goes on at offset a/x |
| 4 | `c_lld` | a local integer (y: 8 * slot) -> a/x |
| 5 | `c_lst` | a local integer = a/x (y: 8 * slot) |
| 6 | `scount` | the address of the statement count (a variable, not code) |
| 7 | `c_next` | `NEXT` through the NEXT cache: a = 0 on at the body, 1 the loop ended, 2 interpret it |

## 5. Loading

Run, after preparing the program (`vb_rewrite`), reads record 4 (an
application: from its own banks, the `VBAP` header's bytes 14-15 giving
its size, FORMAT.md 7.3), allocates its banks, copies the code there,
checks the header (`VBNC`, the form, the entries, the banks, record 1's
size), relocates each bank and patches the hook. Anything wrong, or not
enough banks free, and the program runs interpreted, as without record 4.
The banks are freed with the program's. The loader is overlay 5; main
RAM holds the hook, `c_interp` and the entries (about 750 bytes).

## 6. The tools

```
python3 -I -B tools/vbasic.py compile Prog.bas -o Prog.cvt [--report]
python3 -I -B tools/vbasic.py app Prog.bas --compiled --run "VeraBASIC Run.cvt"
```

`--report` lists each statement handed to the interpreter and why, at its
source line as `check` gives errors (`Prog.bas:12: PRINT interpreted: ...`). The
output is the same bytes for the same source (but the file's date).
Gate `vb_compile` (`tools/gate_vb_compile.sh`) runs the core tests, the
manual's listings, random programs and the speed programs interpreted
and compiled, and compares the logs.

## 7. What is next

The editor's *File > Make application...* has no *compiled* box yet; the
compiler is on the PC only. Arrays, `FOR` itself, `GOSUB`/`RETURN`,
string and float expressions are interpreted; arrays of integers are the
likeliest next step (`M%(I%) = A%` is most of BM7's time).
