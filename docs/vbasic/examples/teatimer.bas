' Tea Timer (DECISIONS V730, V731): a made application that looks like
' Veranda's own: its Veranda Look 3 colour icon and its own small icon
' (ICON DATA), the window, the menus, the status bar; the small icon
' again in its About box (PICTURE$ reads the icons' rows too). Make it
' with File > Make application... in VeraBASIC (or tools/vbasic.py app).
OPTION INTEGER
APP NAME "Tea Timer", CLASS "TeaTimer", VERSION "1.0", AUTHOR "Veranda"
APP DESCRIPTION "Counts down while the tea steeps."
' the colour icon: 32 rows of 32, "." none, "K" the ink, "a"-"o" the
' icons' colours (as the icon editor saves them; APP ICON "file.txt"
' reads such a file instead)
ICON DATA "................................", "................................"
ICON DATA "................................", "................................"
ICON DATA "..............KKKK..............", ".............KiiiiK............."
ICON DATA ".............KikkjKc............", "..........KKKKKKKKKKKK.......KKK"
ICON DATA ".........KhhhhhhhhhhhhK.....Khhh", ".........KhiiiiiiiiiijKc...Khiij"
ICON DATA ".........KhiiiiiiiiiijKc..KhiijK", ".........KKKKKKKKKKKKKKc.KhiijKc"
ICON DATA "....KKKKKKhhhhhhhhhhhhKK.KhijKcc", "...KhhhhKhiiiiiiiiiiiihhKhijKcc."
ICON DATA "..KhijjjKihhhhiiiiiiiijKhijKcc..", "..KhjKKKiihhhhiiiiiiiiijKhKcc..."
ICON DATA ".KhijKhiiiiiiiiiiiiiiiiijKKc....", ".KhjKKhiiiiiiiiiiiiiiiiijjKc...."
ICON DATA ".KhjKKhiiiiiiiiiiiiiiiiijjKc....", ".KhihKhiiiiiiiiiiiiiiiiijjKc...."
ICON DATA "..KhjKhjjjjjjjjjjjjjjjjjjjKc....", "..KhihKjjjjjjjjjjjjjjjjjjjKc...."
ICON DATA "...KhjKiiiiiiiiiiiiiiiiijjKc....", "....KKhiiiiiiiiiiiiiiiiijjKc...."
ICON DATA ".....KhiiiiiiiiiiiiiiiiijjKc....", ".....KhjjjjjjjjjjjjjjjjjjjKc...."
ICON DATA "...KKKhjjjjjjjjjjjjjjjjjjjKKK...", "..KiiiKKKKKKKKKKKKKKKKKKKKiiiK.."
ICON DATA "..KijjjjjjjjjjjjjjjjjjjjjjjjdKc.", "..KidddddddddddddddddddddddddKc."
ICON DATA "...KKKKKKKKKKKKKKKKKKKKKKKKKKcc.", "....cccccccccccccccccccccccccc.."
' the small icon (the list, the small icons, the sidebar): 16 rows of 16
ICON DATA "................", "................"
ICON DATA "................", ".....KKKKKK...KK"
ICON DATA "....KiiiiiiK.Khh", "....KKKKKKKKKhjK"
ICON DATA "..KKKiiiiiiKKhjK", ".KhhKiiiiiiKhjKc"
ICON DATA "KhjKiiiiiiiiKKcc", "KhKiiiiiiiiiiKc."
ICON DATA "KhhKiiiiiiiiiKc.", ".KhKiiiiiiiiiKc."
ICON DATA ".KKiiiiiiiiiiKK.", "KjjjjjjjjjjjjjjK"
ICON DATA "KjjjjjjjjjjjjjjK", ".KKKKKKKKKKKKKKc"
WINDOW #1, 22, 12, 36, 16, "Tea Timer", CLOSE, FRAME, SHADOW, STATUS 2
WINDOW USE #1
MENU "Tea Timer" : ITEM "About Tea Timer", About
MENU "File" : ITEM "Quit", DoQuit, "Q"
MENU "Tea" : ITEM "Green tea (2 minutes)", GreenTea, "G" : ITEM "Black tea (4 minutes)", BlackTea, "B"
  ITEM "Herbal tea (6 minutes)", HerbalTea, "H" : ITEM "Stop", StopTea, "S"
MENU SHOW
left = 0
tea$ = "No tea"
ShowTime
TIMER 1, 60 CALL Tick
ON CLOSE #1 CALL DoQuit
ON QUIT CALL DoQuit
ON CLOSE #2 CALL CloseAbout
WAIT EVENTS

SUB GreenTea
  Start "Green tea", 120
END SUB

SUB BlackTea
  Start "Black tea", 240
END SUB

SUB HerbalTea
  Start "Herbal tea", 360
END SUB

SUB Start(t$, s)
  tea$ = t$
  left = s
  ShowTime
END SUB

SUB StopTea
  left = 0
  tea$ = "Stopped"
  ShowTime
END SUB

SUB Tick
  IF left = 0 THEN EXIT SUB
  left = left - 1
  IF left = 0 THEN
    tea$ = "Your tea is ready"
    PLAY 0, "T160 O5 L8 E G > C"
    ShowTime
    MSGBOX "Your tea is ready.", "Tea Timer"
  ELSE
    ShowTime
  END IF
END SUB

SUB ShowTime
  WINDOW USE #1
  PATTERN 0 : BOX 0, 0, 287, 100 : PATTERN 1
  FONT UI
  STYLE BOLD
  m$ = MID$(STR$(left \ 60), 2)
  s$ = RIGHT$("0" + MID$(STR$(left MOD 60), 2), 2)
  TEXT 100, 50, m$ + ":" + s$
  STYLE 0
  WINDOW STATUS #1, tea$, TIME$
END SUB

SUB About
  WINDOW #2, 30, 20, 30, 9, "About Tea Timer", CLOSE, FRAME, SHADOW
  WINDOW USE #2
  ' the small icon's rows as a picture (its colours dithered)
  RESTORE SmallIcon
  BITMAP 8, 12, PICTURE$(DATA)
  FONT UI
  TEXT 40, 20, "Tea Timer 1.0"
  TEXT 40, 36, "Counts down while the tea steeps."
  WINDOW USE #1
END SUB

SUB CloseAbout
  WINDOW CLOSE #2
END SUB

SUB DoQuit
  SOUND OFF
  END
END SUB

SmallIcon:
DATA 16, 16
DATA "................", "................", "................", ".....KKKKKK...KK"
DATA "....KiiiiiiK.Khh", "....KKKKKKKKKhjK", "..KKKiiiiiiKKhjK", ".KhhKiiiiiiKhjKc"
DATA "KhjKiiiiiiiiKKcc", "KhKiiiiiiiiiiKc.", "KhhKiiiiiiiiiKc.", ".KhKiiiiiiiiiKc."
DATA ".KKiiiiiiiiiiKK.", "KjjjjjjjjjjjjjjK", "KjjjjjjjjjjjjjjK", ".KKKKKKKKKKKKKKc"
