/* Veranda Console (DECISIONS V407): HELP, and HELP with a command's name.
   Bank B_HELP (record 5): the texts and this code; called through xcall,
   so the console's LOW (scr_line) is at hand and this bank stays mapped
   while it prints (appBank is it meanwhile).

   MIT licence (LICENSE). */
#include <string.h>
#include "con.h"

static const char *const all[] = {
    "Veranda Console: type a command, or a line of BASIC (VeraBASIC) to run it at once.",
    "",
    "Files (MS-DOS names)            The X16's DOS command",
    "  DIR [name] [/W]  list         DOS\"$\"  or @$       list",
    "  CD [folder]      change, show DOS\"CD:folder\"      change folder",
    "  MD, RD folder    make, remove DOS\"MD:x\", DOS\"RD:x\" make, remove",
    "  COPY from to     copy         DOS\"C:new=old\"     copy",
    "  DEL name         delete       DOS\"S:name\"        delete (scratch)",
    "  REN old new      rename       DOS\"R:new=old\"     rename",
    "  TYPE, MORE name  show a text  DOS\"I\"             initialise",
    "                                DOS  or @           the drive's status",
    "BASIC (VeraBASIC)               The console",
    "  10 PRINT \"HI\"    a program line CLS  clear     VER  versions",
    "  RUN [line]       run it         MEM  memory    DATE, TIME [new]",
    "  LIST [10-50]     show it        ECHO text      HELP [command]",
    "  NEW, CLR         clear it, vars EXIT  quit",
    "  LOAD, SAVE name  a .bas file",
    "",
    "A program's name runs it: a .PRG (BASIC runs it), a .bas (here), a .BAT script;",
    "a Veranda program or a document opens as from the desktop. Names with blanks:",
    "\"in quotes\". Tab completes a name, Up and Down bring lines back, PgUp shows",
    "what scrolled away, Ctrl+C stops a program. HELP DIR (and so on) says more.",
    0 };

struct one { const char *name; const char *text; };
static const struct one ones[] = {
    { "DIR", "DIR [folder or name] [/W]: the files and folders (sizes, dates); * and ? match\n"
             "any characters and one (DIR *.BAS); /W only the names, across. DIR /VERANDA/APPS" },
    { "CD", "CD folder: the current folder (CD .., CD /, CD /DOCUMENTS, CD Letters);\n"
            "CD alone shows it. CHDIR is the same. The prompt shows it too." },
    { "MD", "MD name: a new folder (MKDIR is the same)." },
    { "RD", "RD name: removes an empty folder (RMDIR is the same)." },
    { "COPY", "COPY from to: a copy of a file, under a new name or into a folder;\n"
              "COPY *.BAS /DOCUMENTS/Old copies many into a folder. Names with blanks in quotes." },
    { "DEL", "DEL name: deletes a file (ERASE is the same); DEL *.TMP many; DEL *.* asks first." },
    { "REN", "REN name new: renames a file in its folder (RENAME is the same)." },
    { "TYPE", "TYPE name: shows a text file (UTF-8 too); Ctrl+C or Esc stops it." },
    { "MORE", "MORE name: a text file a screen at a time; Space the next, Return a line, Q stops.\n"
              "TYPE name | MORE is the same." },
    { "DOS", "DOS\"command\" as X16 BASIC's: DOS\"$\" the list, DOS\"CD:name\", DOS\"S:name\" deletes,\n"
             "DOS\"R:new=old\" renames, DOS\"C:new=old\" copies, DOS\"MD:x\", DOS\"RD:x\", DOS\"I\";\n"
             "DOS alone shows the drive's status (\"00, OK,00,00\"). @ is short for it:\n"
             "@$, @CD:name, @S:name, and @ alone the status." },
    { "RUN", "RUN: the program in memory, its variables cleared; RUN 100 from line 100;\n"
             "RUN \"name\" loads a .bas program and runs it. Ctrl+C stops it." },
    { "LIST", "LIST: the program; LIST 100 one line, LIST 100-200, LIST -50, LIST 300-." },
    { "NEW", "NEW: the program and its variables are cleared. CLR clears only the variables." },
    { "LOAD", "LOAD \"name\": a .bas text file becomes the program in memory (\".bas\" may be left out)." },
    { "SAVE", "SAVE \"name\": the program to a .bas file (VeraBASIC opens it too)." },
    { "BASIC", "A line that is not a command is VeraBASIC, run at once: PRINT 2+2,\n"
               "FOR I=1 TO 5: PRINT I: NEXT, A$=\"Veranda\". Variables stay for the next line.\n"
               "A line that starts with a number is stored in the program (10 PRINT A$);\n"
               "the number alone deletes that line. VeraBASIC is structured BASIC with\n"
               "Veranda's extensions; the X16's own ROM BASIC is Options > BASIC (keep\n"
               "Veranda) on the desktop." },
    { "MEM", "MEM: the RAM banks for programs and free, the console's, main RAM for a\n"
             "program's names, the program's size." },
    { "VER", "VER: the console's, VeraBASIC's and Veranda's versions." },
    { "CLS", "CLS: a clear screen (Ctrl+L); what was there stays in the scrollback." },
    { "DATE", "DATE shows the date; DATE 2026-11-29 sets it (the X16's clock)." },
    { "TIME", "TIME shows the time; TIME 14:05 (or 14:05:30) sets it." },
    { "ECHO", "ECHO text shows it; in a script ECHO OFF hides its lines, ECHO ON shows them." },
    { "BAT", "A script: a text file NAME.BAT, its lines typed one after the other. Type its\n"
             "name to run it. AUTOEXEC.BAT in /DOCUMENTS runs when the console starts." },
    { "EXIT", "EXIT: back to the desktop (Ctrl+Q, Console > Quit)." },
    { 0, 0 } };

static const char *const alias[] = { "CHDIR", "CD", "MKDIR", "MD", "RMDIR", "RD", "ERASE", "DEL",
    "RENAME", "REN", "@", "DOS", "CLR", "NEW", "SCRIPT", "BAT", 0 };

static void put_text(const char *t)
{
    char line[80];
    unsigned char n;
    while (*t) {
        for (n = 0; *t && *t != '\n' && n < 79; )
            line[n++] = *t++;
        line[n] = 0;
        if (*t == '\n')
            ++t;
        scr_line(line);
    }
}

void help_show(void)
{
    unsigned char i;
    const char *a = help_arg;
    if (!*a) {
        for (i = 0; all[i]; ++i)
            put_text(all[i][0] ? all[i] : " ");
        return;
    }
    for (i = 0; alias[i]; i += 2)
        if (!strcmp(a, alias[i]))
            a = alias[i + 1];
    for (i = 0; ones[i].name; ++i)
        if (!strcmp(a, ones[i].name)) {
            put_text(ones[i].text);
            return;
        }
    scr_line("No help on that: HELP alone lists the commands.");
}
