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

Tried with one application, a sudoku: the screen, cell and button input, the
puzzle lists and message boxes work in the desktop build of PumpkinOS.

Not done: menus (help, about), saving data, other component types, databases,
drawing, sound, network. Only the calls the sudoku makes are implemented; any
other call returns 0, so other applications will most likely not work.
The thick lines between the 3×3 boxes are drawn by the runtime, not by the
application's form.
