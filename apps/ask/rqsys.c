/* Veranda Ask: the system prompts of another program's request (rq.c,
   DECISIONS V199, V600), in overlay 10's bank (bLog), not overlay 11's
   (V671: its room); auth.c's chat sends them from there (rq_sb, rq_sa,
   rq_sn), nothing reads them in place. Their lengths in main RAM.

   MIT licence (see LICENSE). */
#include <veranda.h>
#include "claude.h"
extern const char rq_sys[], rq_gen[];
#pragma rodata-name ("OVL10RO")

/* a request's own (the text actions: Veranda Write's) */
const char rq_sys[] =
    "You are a writing assistant inside Veranda Write, a word processor on a Commander X16. "
    "The user's message has a task and a text between a line <<<TEXT and a line TEXT>>>. "
    "Return only the result: no introduction, no comment, no quotation marks around it, "
    "not the markers, no Markdown (no headings, no * or ** for emphasis, no tables, no code blocks). "
    "Keep the text's paragraphs: one line break between two paragraphs. "
    "Keep the text's language unless the task is to translate it. "
    "Use plain characters only (letters, also Polish ones, digits, punctuation); no emoji.";

/* (V600) a custom request with no AI.SYS */
const char rq_gen[] = "Do what the user's message asks.";

/* (V676) the tasks of the text actions (rq.c's rq_start copies one out) */
const char *const a_task[8] = {
    "Task: rewrite the text so that it reads clearly and naturally. Keep its meaning, its tone and about its length.",
    "Task: shorten the text to about half its length. Keep its main points and its tone.",
    "Task: correct the grammar, spelling and punctuation of the text. Change nothing else: keep its wording and style.",
    "Task: translate the text into English.",
    "Task: translate the text into Polish, with the Polish letters.",
    "Task: summarise the text in a few sentences, in the text's language.",
    "Task: answer the question below about the text, in the language of the question.",
    ""
};

/* (their lengths in main RAM: from rq_sysn, rq_genn below, made by the
   C compiler; a string's pool goes out at the file's end in OVL10RO) */

#pragma rodata-name (push, "RODATA")
const unsigned int rq_sysn = sizeof rq_sys - 1, rq_genn = sizeof rq_gen - 1;
#pragma rodata-name (pop)
