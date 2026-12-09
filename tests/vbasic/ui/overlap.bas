' Overlap (V780, V781): drawing into a window under another is clipped to
' its visible part; the top window closed gives back what it covered; a
' window under another closed: the chrome under it drawn again (gate vb_ui)
OPTION INTEGER
WINDOW #1, 2, 3, 40, 30, "One", FRAME, SHADOW, STATUS 2
WINDOW USE #1
FOR i = 0 TO 200 STEP 10
  LINE 0, i, 300, 200 - i
NEXT
WINDOW #2, 30, 12, 30, 24, "Two", CLOSE, FRAME, SHADOW
WINDOW #3, 20, 20, 30, 16, "Three", CLOSE, FRAME, SHADOW, STATUS 2
WINDOW USE #3
TEXT 10, 20, "three"
WINDOW USE #1
INVERT 100, 10, 300, 150
TEXT 10, 120, "one, under two and three"
WINDOW STATUS #1, "status of one", "right"
WINDOW USE #2
BOX 0, 0, 50, 50
WINDOW CLOSE #3
WINDOW #4, 50, 40, 24, 12, "Four", CLOSE, FRAME, SHADOW
WINDOW USE #4
TEXT 8, 20, "four"
WINDOW CLOSE #2
END
