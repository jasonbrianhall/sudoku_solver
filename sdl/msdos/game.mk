# What msdos/Makefile builds here: the game and the shared solver / generator
GAME        := sudoku_sdl
EXE         := SUDOKU.EXE
DISTDIR     := SUDOKU
EXTRA_SRCS  := ../../shared/sudoku.cpp ../../shared/generatepuzzle.cpp
EXTRA_CFLAGS := -I../../shared
DIST_FILES  :=
