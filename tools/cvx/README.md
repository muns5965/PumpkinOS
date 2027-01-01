# CellVic applications (.cvx) on Palm OS — prototype

CellVic OS was a Korean PDA system (JTEL, about 1999–2001). Its applications are
68000 programs with an API much like that of Palm OS. This tool wraps one into a
Palm application; PumpkinOS itself is not changed.

    ./build.sh app.cvx out.prc      # needs m68k-linux-gnu-gcc, python3

No CellVic SDK, firmware or application is included here or needed to build.
Bring your own `.cvx`, and do not publish the resulting `.prc`: it contains it.

## How it works

* `cvx2prc.py` takes the a.out program, its relocation records and the form
  resource out of the `.cvx` and stores them as resources of a PRC.
* `runtime.c` relocates the program on the heap, redirects its system call
  stubs (`moveq #n,d0; trap #1..7`) to C functions and calls its `AppMain`.

## State

Twenty-one applications, desktop build of PumpkinOS only (not tried on a phone).
"Play" means input beyond the first screen was tried.

| application | converts | first screen | play | not done / noted missing |
|---|---|---|---|---|
| sudoku | yes | ok | cell and button input | menus |
| chess | yes | ok | a move and the reply | FMSetFont, 045a |
| janggi | yes | menu | start shows the board as on the device; a pawn moves | FMSetFont and menus untried |
| freecell | yes | ok | new game deals | FMSetFont; card moves untried |
| sachunsung | yes | ok (greys) | tiles appear; matching untried | InvRec |
| vexed | yes | ok, with the button pictures | one block move | FMSetFont |
| omok | yes | ok | stones are placed | CheckBoxSelectOn, SetPatternFill |
| alba | yes | title and board in greys | play untried | FMSetFont, strx_printv |
| clock | yes | time, calendar and lunar date | untried | FMSetFont; words of another program's tables are not seen |
| pharaoh | yes | board, walls and buttons; level and move count missing | untried | SoundOff, AlarmSoundOn |
| godori | yes | panics | - | writes the screen address register |
| bluemarble | no | - | - | program over 64 KB |
| reading log | yes | counts, buttons, list with its rows | add, edit (tap the row) and delete (menu) of a Korean title, kept after a restart | dates show as 2026/12/31, not 년 월 일 |
| cash book | yes | buttons and total | add, edit (tap the amount) and delete (menu), kept after a restart | note pop-up of a row not shown |
| ARam (alarm) | yes | settings screen | untried | arrows, default message and toggle marks missing; no alarm |
| ACON | yes | black screen | - | cause not looked into |
| subway, puzzle bobble, bible, picture viewer, UTF-8 font library | no | - | - | program over 64 KB; the viewer also looks for the library |

## Forms, dialogs and input

Dialog boxes (resource type 52) are laid out like forms (type 50). Forms are
copied to RAM so that a program can write into its components. Buttons, check
boxes, tables with their draw callback, scroll bars and one-line fields are
drawn and take taps; fields take Korean (CP949) from the system keyboard. Not
The menu button of the system
opens the application's menu (resource type 51); an item arrives as
MENUSELECTEVENT. Message boxes have OK, OK/cancel or yes/no buttons. Not
there: list components, fields of several lines, pop-up lists. A light grey
rectangle over text (the highlight of a row) is shown as a frame.

Borders follow the BorderStyle of a component (dotted, rounded), fields have a
dotted line under each line and dialog titles are white on black.

Active areas (ActiveAreaEnable and the touch down/up events) and the pen
events of pictures are there, for key pads drawn by the application. Message
boxes, lists, menus and dialogs give back the screen as it was under them.

## Screen switching and time

`ChangeWindow` sends pictures and filled rectangles to the application's 4 bit
buffer; lines, shapes and text are not drawn there. The units of
`RefTimeRead` (milliseconds) and `RefFineTimeRead` (microseconds) are
assumptions, the SDK headers do not say.

## Databases

- `MemoDB`, built into the device, is made empty (text and date, both strings)
  when a program first asks for it, in that program's own database; programs do
  not share it.
- The database is closed after every change. PumpkinOS saves the next record
  number only at close; without this, a program ended by the system could lose a
  record to a new one at the next start.
- `FMSetFont(0)` selects a small 3x5 font of our own (ASCII, small letters shown
  as capitals). Other font numbers use the system font.

`cvdb.c` keeps the DBM calls in one Palm database for each application
(`CvDB_` and its id), so tables, categories and records last. The format has a
version number; a database of another version is left alone. A call that is not
there, or a write that fails, returns an error and never success.

- At most 4 open scans, as in the SDK. A record is deleted for good whatever
  the kind of deletion asked for. Dropping a category keeps its records, in
  category 0.
- Applications do not see each other's tables.
- While AppMain(REQ_INITDB) runs, every database call fails: tables are made at
  the normal start.
- Not there: field changes of a table, index scans, record status, sync, the
  list of tables.

`test/run.sh` runs a CellVic program of its own twice over one store: add,
change and delete, Korean strings, order, categories, errors, what is there
after it is closed from outside, and that a second id sees none of it. A full
storage is not tried.

## Kana and posted keys

The Korean fonts have no kana, so the runtime draws CP949 hiragana and katakana
from PumpkinOS's Japanese font (`kana.h`, made by `mkkana.py`). Keys which a
program posts itself (KEYBOARDEVENT through EventPut, as the memo pad's kana
keyboard does) go to the field which has the keys.

## Saved state and diagnostics

* `GetAppStatusInfo` / `SetAppStatusInfo` keep the two blocks of an application
  in the unsaved preferences. Saving and reading back has not been tried yet.
* Every call which is not implemented returns 0 and is written once to a memo,
  "CellVic 진단: <name>", as a hexadecimal number (trap, then call number). The
  memo is rewritten on the next run.

## Data files

`./build.sh app.cvx out.prc data.cvd ...` puts CVD files into the PRC. Each is
one table, made in the program's database when it first runs; a table which is
there is left alone. Number fields are taken to be little endian (not tried: the
one file tried has only text and blobs). Index scans are still missing, which
the transfer information of the subway map needs.

Not done: CVD export, shared libraries, sound, network,
several component types. The thick lines between the 3x3 sudoku boxes are
drawn by the runtime, not by the application's form.

Pictures of buttons and canvases (resource type 55: width and height at 8 and
10, one bit a pixel from byte 24, rows not padded; those marked "CellVic99b" at
24 have 4 bits a pixel from byte 38, shown black from grey 8 on) are drawn with the form. As a
CellVic keeps a program in memory, `AppMain` is first called with REQ_INITDB and
then with NORMAL_START; without that the puzzle had no first level.

The lunar calendar of `SolarToLunarDay` is a table for 1999 to 2049 in
`lunar.h`, written by `mklunar.py` from the korean_lunar_calendar package.

## CellVic module (add-on for PumpkinOS)

`module/build.sh` makes `CellVic.prc`: the converter (the same conversion as
`cvx2prc.py`, as a 68K program), the runtime and the colours. `build_android.sh`
bundles it in the APK.

- Share a `.cvx` (or `.cvd`) with PumpkinOS. The module makes the Palm
  application and says how it went. A new file replaces the kept one, and a new
  application the old one, only once it is complete: after a failure the old
  application and the old file are still there. Records are in databases of
  their own.
- To upgrade the module alone, raise the default `VERSION` in `module/build.sh`
  (commit it: the APK is built with it), build, and share the new
  `CellVic.prc`. The applications are made again from the kept files. An older
  module bundled with a later APK does not replace a newer one.
- `CELLVIC_CFLAGS=-DFAULT_PUT` (storage full) and `-DFAULT_KILL` (stopped
  while replacing) make builds for testing those failures.
