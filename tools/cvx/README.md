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

Tried with six applications on the desktop build of PumpkinOS (not on a phone):

| application | result |
|---|---|
| sudoku | screen, cell and button input, puzzle lists, message boxes |
| vexed | first level shows, one block move works; bottom buttons clipped, extra labels |
| omok | board shows, tapping places stones; menus and saving not done |
| clock | screen shows; date and time are not read |
| pharaoh | only the bottom buttons show |
| alba (accounts book) | shows "GetAppStatusInfo" error, then panics reading address 0 |

Not done: menus (help, about), saving data, databases, date and time, sound,
network, several component types. Any call that is not implemented returns 0.
The thick lines between the 3x3 sudoku boxes are drawn by the runtime, not by
the application's form.
