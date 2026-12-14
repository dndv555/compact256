# Compact256

<p align="center">
  <img src="icon.png" width="1024" height="1024" alt="Compact256 icon">
</p>

![Language](https://img.shields.io/badge/Language-C99-orange)
![License](https://img.shields.io/badge/License-GPLv3-red)

![Bullet](https://img.shields.io/badge/Bullet-2248-yellow?logo=lichess&logoColor=white)
![Blitz](https://img.shields.io/badge/Blitz-2041-yellowgreen?logo=lichess&logoColor=white)
![Rapid](https://img.shields.io/badge/Rapid-2226-green?logo=lichess&logoColor=white)

Bot Profile on Lichess: https://lichess.org/@/compact256

A small UCI chess engine written in C99, with **standard chess and Chess960**
support, an embedded opening book and a correction table learned from the
engine's own Lichess games.

* Portable C99, no dependencies except libc: one `gcc` invocation builds it.
* No NNUE, no external files, no huge endgame tables, single-threaded.
* Binary size: **209 KB** with `-O3 -flto -march=native`, **174 KB** with `-O2`
  (limit for this project: 256 KB).
* Legal move generation, Chess960 castling, pin-aware legality checks.

## Build

### Linux / macOS / POSIX

```sh
make            # portable optimised build (-O2) -> ./compact256
make native     # tuned for the build machine (-O3 -flto -march=native)
make debug      # -O0 -g
make test       # build and run tests.sh
```

`make native` (and `make windows` on the host) needs GCC or Clang and GNU make.
The `-march=native` binary will not start on older CPUs, use plain `make` for
portable builds.

### Windows

Use MinGW-w64 (`MSYS2`, `w64devkit`, `TDM-GCC`, `MinGW.org`) with
`mingw32-make`:

```bat
mingw32-make -f Makefile.win            :: portable build (-O2) -> compact256.exe
mingw32-make -f Makefile.win native     :: optimised for this CPU
mingw32-make -f Makefile.win debug
mingw32-make -f Makefile.win test       :: runs tests.ps1
mingw32-make -f Makefile.win clean
```

If `mingw32-make` is not on `PATH`, call it directly, e.g.
`C:\msys64\mingw64\bin\mingw32-make.exe -f Makefile.win`.

## Usage

The engine speaks UCI:

```text
uci
isready
position startpos moves e2e4 e7e5
go movetime 1000
quit
```

Options:

| Option | Type | Default | Description |
| --- | --- | --- | --- |
| `Hash` | spin, 1..1024 | 16 | transposition table size in MB |
| `OwnBook` | check | true | use the embedded opening book |
| `UCI_Chess960` | check | false | encode castling as king-to-rook (Chess960) |

For Chess960 send `setoption name UCI_Chess960 value true` before `position`.
Standard and Chess960 castling encodings are accepted on input, and the engine
prints king-to-rook in 960 mode, as required by the UCI specification.

Extra commands beyond UCI:

```text
go perft N              perft with per-move split, NPS and speed
selfplay GAMES DEPTH [MS]  engine plays itself, checking every move for legality
book                    book / correction statistics
d                       print the current board
```

The `info` output contains the usual `nps` field and a human readable line:

```text
info depth 9 score cp 15 nodes 379623 nps 794438 time 477 pv d5e6
info string speed 794.4 kn/s
```

## Speed

Measured on the development machine (single thread, `-O3 -flto`):

| Test | Result |
| --- | --- |
| Kiwipete, `go depth 9` | 379,623 nodes, 0.46–0.57 s, 0.66–0.82 Mn/s |
| Kiwipete, `go depth 11` | 1,631,901 nodes, 2.17 s, 0.75 Mn/s |
| Start position, `go movetime 1000` | depth 12, 877 kn/s |
| Chess960 position, `go depth 10` | 288,514 nodes, 0.31 s, 0.93 Mn/s |
| `go perft 6` (start position) | 119,060,324 nodes in 3.94 s, 30.2 Mn/s |

Time management (`wtime/btime/winc/binc/movestogo/movetime`) keeps about
1–10 seconds per move in normal games and never overruns the allotted time by
more than a few milliseconds.

## Opening book

`book_data.h` and `corr_data.h` are generated headers embedded into the binary.
The book is stored as plain UCI move sequences and replayed at startup into a
Zobrist-keyed hash, so transpositions collapse automatically.

* **270 named openings** (Sicilian Najdorf/Dragon/Sveshnikov/Alapin/Panov,
  French Winawer/Tarrasch, Caro-Kann, Queen's Gambit, Slav, Grünfeld,
  Nimzo-Indian, King's Indian, Benoni, Ruy Lopez, Italian, Scotch, Vienna,
  King's Gambit, English, Reti, Alien Gambit, Martian Gambit, ...).
* **276 real games** (World Championship matches, Candidates tournaments,
  games of Fischer, Kasparov, Karpov, Anand, Kramnik, Carlsen, Caruana, Ding,
  Gukesh and others).
* **308 opening/middlegame lines** from the bot's own Lichess games, cut before
  the first losing mistake.
* **97 correction positions** from analysed losses and draws: the engine
  replaces a known bad move with the move found during analysis.

Every line and every correction is validated at startup: illegal or truncated
entries are ignored, and `book` reports `bad 0` for the shipped data.

## Tests

`tests.sh` (Linux/macOS) and `tests.ps1` (Windows) run 25 checks: standard
perft (including 4,865,609 nodes from the start position), mate and tactic
tests, book integrity, book content counts, correction loading, an OwnBook=off
search, a 10-game self-play consistency check and a Chess960 perft.

```sh
make test
# or
./tests.sh ./compact256
```

Windows:

```bat
powershell -ExecutionPolicy Bypass -File tests.ps1 -E .\compact256.exe
```

Two optional scripts validate Chess960 against
[python-chess](https://python-chess.readthedocs.io/) (`pip install chess`):

```sh
python tests/chess960_perft.py ./compact256   # perft on 2000+ FENs, all 960 starts
python tests/chess960_play.py  ./compact256   # short games, checks every bestmove
```

The Chess960 generator, FEN parsing (X-FEN and Shredder-FEN), make/unmake and
castling were verified on 2,182 python-chess positions (all 960 start layouts,
bare king+rook positions, random playouts, positions right after castling).

## Repository layout

```text
Makefile              Linux/macOS build
Makefile.win          Windows build (MinGW-w64)
board.c               bitboards, FEN, make/unmake, attacks, pins, hashing
movegen.c             move generation, legality, perft
eval.c                material, PSQT, mobility, pawns, king safety
book.c                embedded book and correction table
book_data.h           generated book data (270 openings, 276 games, 308 lines)
corr_data.h           generated correction table (97 positions)
tt.c                  transposition table (2 entries per bucket)
search.c              negamax, PVS, quiescence, null move, LMR, killers,
                      history, aspiration windows, futility, LMP
uci.c                 UCI loop, time management, self-play
util.c                squares, moves, board printing, timing
tests.sh              POSIX test suite
tests.ps1             Windows test suite
tests/                optional python-chess tests for Chess960
LICENSE               GNU General Public License v3.0
```

## Publishing to GitHub

```sh
cd repository
git init
git add .
git commit -m "Compact256 UCI chess engine"
git branch -M main
git remote add origin https://github.com/<user>/compact256.git
git push -u origin main
```

The `.gitignore` already excludes binaries, object files and local editor
configuration.

## License

Compact256 is free software: you can redistribute it and/or modify it under the
terms of the **GNU General Public License, version 3** (`GPL-3.0-or-later`) as
published by the Free Software Foundation. See [LICENSE](LICENSE) for the full
text.

This program is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A
PARTICULAR PURPOSE. See the GNU General Public License for more details.
