# What's new

What changed in each version of Veranda, newest first. Veranda Update
brings a card up to date (see [Veranda Update](Veranda-Update.md)).

## Veranda 1.0.6

### New programs

- **[Veranda Shop](Shop.md)** installs, updates and removes Veranda's
  optional programs, one by one, free: the games, the music and video
  players and Veranda Composer, Veranda Chat, Claude, Ask, Gemini and
  Gopher, and VeraBASIC. The main package is smaller without them. A
  card that has them keeps them, and Veranda Update brings them up to
  date with the rest.
- **[Veranda Web](Web.md)**: simple web pages through the Wi-Fi modem,
  over http and https, with links, forms, pictures, FrogFind for
  searching, bookmarks, Find, Save as text and a dark mode.
- **[Veranda Console](Console.md)**: a command line in a window. Lines
  of VeraBASIC run at once, and files are handled with MS-DOS's
  commands (DIR, CD, COPY ...) or the X16's DOS command.
- **[Veranda Pictures](Pictures.md)**: JPEG, PNG, GIF and BMP pictures
  in 256 colours.
- **[Veranda PDF](PDF.md)** (in Office): the text of PDF files, a page
  at a time, with Find, Go to page and Polish letters.
- **[Veranda Composer](Veranda-Composer.md)** is in Veranda Shop: loops
  and songs on the YM2151, with its own drum kit and demo songs. New
  lesson: [Your first song](Your-first-song.md).

### The desktop

- **Shut down**: **Veranda > Shut down...** (Alt+F4 on the desktop)
  turns the X16 off, restarts it or goes to BASIC. See
  [Shut down](The-desktop.md#shut-down).
- **Start at power on**: Preferences chooses whether Veranda starts when
  you switch the X16 on. See
  [Preferences](Preferences.md#start-veranda-when-the-x16-is-switched-on).
- **A screen saver**: Pipes, Stars and Clock, over a program that keeps
  running, and Blank screen as before. See
  [The Screen saver page](Preferences.md#the-screen-saver-page).
- **Folders for the programs**: the Apps window has eight folders, each
  with its own icon: Office, Internet, AI, Graphics, Music and Video,
  Games, Programming and Tools. The desk accessories are in Office;
  Preferences and Veranda Update stay in Apps. On a card from before,
  the first start after the update moves Veranda's programs into their
  folders once. See
  [The programs' folders](Files-and-folders.md#the-programs-folders).
- **Veranda > Programs** lists every program by its folder, then
  Preferences and Veranda Update. **Recent programs** and **Recent
  documents** hold the last five of each. See
  [Programs and recent items](The-desktop.md#programs-and-recent-items).
- **Search in the Apps window** finds programs in its folders too. See
  [Search](The-desktop.md#search).
- **A start screen**: while Veranda starts, a sage-green screen with the
  word Veranda and a bar that fills. See
  [The start screen](The-desktop.md#the-start-screen).
- Pictures and web pages have their own icons on the desktop, and
  Veranda Web and Veranda Console have their small icons in the list.

### Every program

- **The same keys everywhere**: Ctrl+N New, Ctrl+O Open, Ctrl+S Save,
  Ctrl+Z Undo, Ctrl+F Find and Ctrl+Q Quit wherever a program has the
  command. Each menu shows its keys, and a key a menu shows always
  works. Ctrl+Down no longer quits a program. See
  [Keyboard shortcuts](Keyboard-shortcuts.md#everywhere).
- **An hourglass pointer** while a program reads or writes a file or
  waits for the network. Veranda Composer shows a box with a bar while
  it opens or saves a song.
- **Undo many steps in [Paint](Paint.md) and
  [Colour Paint](Colour-Paint.md)**: Edit > Undo (Ctrl+Z) goes back
  many steps and Edit > Redo (Ctrl+Y) forward again; the menu shows how
  many steps are left.
- **Shut down asks about unsaved work** in more programs: Veranda
  Write, Paint, Colour Paint, Veranda Composer and VeraBASIC now say
  when a document has changes that are not saved, as Veranda Edit does.
- **[Veranda Shop](Shop.md)** shows a small picture of each program on
  its page, and Remove also takes the program off the dock.
- **Polish letters** in [Veranda Radio](Radio.md)'s song tags and in
  [Veranda Maps](Maps.md)' place names. A letter Veranda lacks shows
  without its accent instead of "?".
- **[Veranda PDF](PDF.md)** reads most PDF files made today: those of
  office programs and web browsers, compressed object streams, Polish
  letters, ligatures and curly quotes; tables of contents, tables and
  lists keep their lines.

### Sounds

- **Robot sounds**: an optional second set of system sounds in the
  voice of a retro robot. Turn it on with **Robot** on the Sounds row of
  Preferences (it is off at first). It stays quiet while a program
  plays its own music. See
  [The Robot sound scheme](Preferences.md#the-robot-sound-scheme).
- A short click is no longer missed while a program plays music, MOD
  Player's close box among them.
- SID Player, Lighthouse Pinball, Harbour Walls and VIDKIT Player keep
  the Robot sounds quiet while they play their own.

### Speed

- **The desktop comes back sooner** when a program quits or is put
  aside with Alt+Tab: Veranda starts it from a copy it keeps in memory
  no program is using. Its start after a program also takes about a
  fifth less time.
- A desk accessory opens sooner over a desktop picture on an X16 with
  512 KB, from the second time on.
- A folder opens a little sooner, and the Apps window turns its pages
  back faster with many programs on a desktop picture.
- Veranda itself starts a little quicker.

### Fixes

- [MOD Player](MOD-Player.md) stops its music before anything else
  when it closes.
- [Veranda PDF](PDF.md): the Open box's title and its PDF button read
  properly.
- [Veranda Update](Veranda-Update.md): safer updates and undo. If
  Veranda does not start after an update cut short, see
  [Troubleshooting](Troubleshooting.md#veranda-does-not-start).

## Veranda 1.0.5

- [Veranda Update](Veranda-Update.md) is about twice as fast: it
  fetches a release's files compressed from one pack, and shows the
  download speed and the time left.
- [Term](Term.md) draws incoming text and scrolls several times faster,
  and [Veranda FTP](Veranda-FTP.md) uploads faster.
- The network programs are steadier on a slow or busy Wi-Fi
  connection.
- The [VeraBASIC](VeraBASIC.md) editor and
  [Veranda Edit](Veranda-Edit.md) scroll many times faster. A click on
  an empty line puts the cursor on that line.
- [Veranda Gopher](Veranda-Gopher.md) shows big menus whole.
- Question and message boxes grow to fit their text, in every program.
  Return answers OK or Yes, and Esc answers Cancel or No.
- New: [Veranda Composer](Veranda-Composer.md), a music program.
