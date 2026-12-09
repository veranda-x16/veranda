/* gate font: the Font Editor with a long-named font, written by tests/font_script.py */
/* shot quitask 970 */
P(0, 320, 240, 0),
P(40, 40, 34, 0),  /* Open: the picker */
P(41, 40, 34, 1),
P(43, 40, 34, 0),
P(200, 250, 213, 0),  /* Gate Sans for a long name tests */
P(201, 250, 213, 1),
P(203, 250, 213, 0),
P(330, 375, 171, 0),  /* size 12 */
P(331, 375, 171, 1),
P(333, 375, 171, 0),
P(400, 430, 157, 0),  /* OK: the font read */
P(401, 430, 157, 1),
P(403, 430, 157, 0),
P(610, 572, 116, 0),  /* the character A */
P(611, 572, 116, 1),
P(613, 572, 116, 0),
P(770, 24, 64, 0),  /* toggle (0, 0) */
P(771, 24, 64, 1),
P(773, 24, 64, 0),
P(810, 270, 34, 0),  /* Quit: asks */
P(811, 270, 34, 1),
P(813, 270, 34, 0),
K(980, 27),  /* Esc: Cancel */
P(1020, 110, 34, 0),  /* Save */
P(1021, 110, 34, 1),
P(1023, 110, 34, 0),
END(1930)
