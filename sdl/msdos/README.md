Sudoku (SDL version) for MS-DOS, FreeDOS and vmdos
==================================================

The SDL3 version of the Sudoku game (../sudoku_sdl.cpp) as a 32-bit
protected-mode (DPMI) DOS program, built with DJGPP on SDL3's DOS port,
which provides the VESA screen, the keyboard and the mouse. The puzzles come
from the same solver and generator as the other versions (../../shared). The
same source builds for Linux and Windows (see ../Makefile). It plays like the
GTK game (../../gtk3): Easy, Medium, Hard, Expert and Extreme puzzles, Hint,
Check, Save / Load and Export to Excel XML.


Running it
----------

    C:\SUDOKU> SUDOKU.EXE

The DPMI host (CWSDPMI) is built into the EXE; under Windows 9x or with
HDPMI32 loaded, that one is used instead.

Requirements:

  * A Pentium or better. Making an Expert or Extreme puzzle takes the solver
    a few seconds in DOSBox (cycles=max) and longer on old machines; under
    vmdos the CPU runs natively.
  * 8 MB of RAM or more.
  * A VESA BIOS (or UniVBE) with a hicolor (15/16/24/32-bit) mode of 640x480
    or more. vmdos provides VESA 3.0.
  * A mouse driver is optional: it can be played with the keyboard alone.


Display
-------

800x600 is used when the card has it (16-bit preferred), else 1024x768, else
the smallest mode of at least 640x480. Options > Display Mode lists the
others; or set SUDOKU_VIDEO before starting:

    SET SUDOKU_VIDEO=640x480x16

Settings go in SUDOKU.INI, a saved game in SUDOKU.SAV and an exported puzzle
in SUDOKU.XML, all next to the EXE.


Playing
-------

Fill the grid so every row, column and 3x3 box holds 1 to 9 once.

Mouse: left-click a cell to count it up (1-9, then empty), right-click to
count it down, middle-click to clear it; the wheel counts too. Or click a
cell and then a number on the pad.

    Arrow keys        move                Tab / Shift+Tab   next / previous cell
    Home / End        row start / end     PgUp / PgDn       column top / bottom
    1-9               put a number in     0, Space, Del, Backspace   clear
    F1 / F2 / F3 / F4 new Easy / Medium / Hard / Expert puzzle
    Shift+F1 or F5    new Extreme puzzle
    Ctrl+H  hint      Ctrl+K  check       Ctrl+Z  undo      Ctrl+C  copy board
    Ctrl+S / Ctrl+L   save / load         F10 / Alt  menus  Ctrl+Q  quit


Building
--------

This builds in Docker: with Docker installed (and no DJGPP
on the PATH) `make` pulls the djfdyuruiry/djgpp image and compiles
everything in one container.

    cd sdl/msdos
    make            build/sudoku_sdl.exe with CWSDPMI inside
    make dist       build/dist/SUDOKU: SUDOKU.EXE, README.TXT, LICENSE.TXT
    make run        play it in DOSBox-X (or DOSBox)
    make clean

`make DOCKER=1` uses Docker even when there is a local DJGPP;
`make DOCKER=0` uses a local DJGPP cross compiler (i586-pc-msdosdjgpp-g++;
prebuilt ones: https://github.com/andrewwutw/build-djgpp/releases).

Everything the build needs besides the compiler is in this folder:

  * SDL3/ -- the part of SDL3 (https://libsdl.org, zlib license, see
    SDL3/LICENSE.txt) that the DOS build compiles: its DOS port, with the
    SDLPoP-DOS changes to its keyboard and mouse handling
  * sdl3-config/ -- SDL's generated config headers for DJGPP
  * cwsdpmi/ -- CWSDPMI r7 by Charles W. Sandmann (see cwsdpmi/src/COPYING.CWS
    and cwsdpmi/bin/cwsdpmi.doc), whose stub goes in front of the EXE

The SDL front end in ../ (appbase, gfx, ui, video, font_data) is the same in
the Minesweeper and Sudoku repositories and comes from the Solitaire
collection's SDL version.


Testing without a keyboard
--------------------------

SDL_GAME_SCRIPT names a file of commands run as if typed and clicked
(wait, move, click, dclick, key, shot FILE.BMP, dump FILE, quit; see the end
of ../appbase.cpp), and SDL_GAME_TRACE a file the startup steps and those
commands are logged to. Use 8.3 file names on plain DOS.
