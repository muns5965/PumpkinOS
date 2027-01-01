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

Tried with nine applications on the desktop build of PumpkinOS (not on a phone):

| application | result | calls noted as missing |
|---|---|---|
| sudoku | screen, cell and button input, puzzle lists, message boxes | none in this run |
| vexed | first level shows, one block move works; bottom buttons clipped | FMSetFont |
| omok | board shows, tapping places stones | CheckBoxSelectOn, SetPatternFill |
| clock | screen shows; date and time are not read | database and date calls |
| pharaoh | only the bottom buttons show | SoundOff |
| alba | title screen; after a tap the game screen is garbled | |
| freecell | title screen; the "new game" button does nothing yet | FMSetFont |
| sachunsung | title picture in greys; a tap shows the tiles | none seen |
| godori | panics reading 0xFFFFFA00 (screen address register) | GetSystemToolStatus, SystemToolDisable |

A tenth, bluemarble, is too large to convert (the program is over 64 KB).

## Saved state and diagnostics

* `GetAppStatusInfo` / `SetAppStatusInfo` keep the two blocks of an application
  in the unsaved preferences. Saving and reading back has not been tried yet.
* Every call which is not implemented returns 0 and is written once to a memo,
  "CellVic 진단: <name>", as a hexadecimal number (trap, then call number). The
  memo is rewritten on the next run.

Not done: menus (help, about), databases, date and time, sound, network,
several component types. The thick lines between the 3x3 sudoku boxes are
drawn by the runtime, not by the application's form.
