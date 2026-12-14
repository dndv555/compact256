# Compact256 - UCI chess engine
#
# Makefile for Linux, macOS and other POSIX systems with GCC or Clang.
# On Windows use the MinGW-w64 / MSYS2 makefile instead:
#
#     mingw32-make -f Makefile.win
#
# Targets:
#     make            portable optimised build (-O2)
#     make native     build tuned for this CPU (-O3 -flto -march=native)
#     make debug      unoptimised build with symbols
#     make test       build and run the test suite
#     make clean      remove objects and the binary

CC       ?= cc
OPT      ?= -O2
CFLAGS   ?= -Wall -Wextra
CPPFLAGS ?=
LDFLAGS  ?= -s
LDLIBS   ?=

CSTD = -std=c99
BIN  = compact256

SRC = board.c movegen.c eval.c book.c tt.c search.c uci.c util.c
OBJ = $(SRC:.c=.o)
HDR = defs.h book_data.h corr_data.h

.PHONY: all native debug test clean windows

all: $(BIN)

$(BIN): $(OBJ)
	$(CC) $(CSTD) $(OPT) $(LDFLAGS) -o $@ $(OBJ) $(LDLIBS)

$(OBJ): %.o: %.c $(HDR)
	$(CC) $(CSTD) $(OPT) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

# Optimised for the machine that runs the build.  The binary will not start
# on older CPUs that lack the instructions picked by -march=native.
native:
	$(MAKE) -B $(BIN) \
		OPT="-O3 -flto -march=native -mno-avx -mno-avx2" \
		LDFLAGS="-flto -s"

debug:
	$(MAKE) -B $(BIN) OPT="-O0 -g" LDFLAGS=""

test: $(BIN)
	bash tests.sh ./$(BIN)

# Cross-compile a 64-bit Windows binary (needs mingw-w64 on the host).
windows:
	$(MAKE) clean
	x86_64-w64-mingw32-gcc $(CSTD) -O2 -s -o compact256.exe $(SRC)

clean:
	rm -f $(OBJ) $(BIN) compact256.exe
