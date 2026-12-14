#!/usr/bin/env bash
# Compact256 test suite.
#
#     ./tests.sh ./compact256
#
# Exits with status 0 only when every check passes.

set -u

E=${1:-./compact256}
ok=0
fail=0

chk() {
    if [ "$2" = "$3" ]; then
        echo "OK   $1"
        ok=$((ok + 1))
    else
        echo "FAIL $1: expected $2, got $3"
        fail=$((fail + 1))
    fi
}

perft() {
    printf 'position fen %s\ngo perft %s\nquit\n' "$1" "$2" |
        "$E" | awk '/Nodes searched/ {print $3}' | tail -n 1
}

best() {
    printf 'position fen %s\ngo depth %s\nquit\n' "$1" "$2" |
        "$E" | awk '/^bestmove/ {print $2}' | tail -n 1
}

book() {
    printf 'position startpos %s\ngo\nquit\n' "$2" |
        "$E" | awk '/^bestmove/ {print $2}' | tail -n 1
}

S="rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"
K="r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1"

chk "perft start 1" 20 "$(perft "$S" 1)"
chk "perft start 2" 400 "$(perft "$S" 2)"
chk "perft start 3" 8902 "$(perft "$S" 3)"
chk "perft start 4" 197281 "$(perft "$S" 4)"
chk "perft start 5" 4865609 "$(perft "$S" 5)"
chk "perft kiwipete 1" 48 "$(perft "$K" 1)"
chk "perft kiwipete 2" 2039 "$(perft "$K" 2)"
chk "perft kiwipete 3" 97862 "$(perft "$K" 3)"
chk "perft kiwipete 4" 4085603 "$(perft "$K" 4)"
chk "perft pos3 5" 674624 "$(perft "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1" 5)"
chk "perft pos4 4" 422333 "$(perft "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1" 4)"
chk "perft pos5 4" 2103487 "$(perft "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8" 4)"

chk "mate-in-1 a" a1a8 "$(best "6k1/5ppp/8/8/8/8/5PPP/R5K1 w - - 0 1" 2)"
chk "mate-in-1 b" g1g7 "$(best "7k/8/5K2/8/8/8/8/6Q1 w - - 0 1" 2)"
chk "queen take" e4d5 "$(best "4k3/8/8/3q4/4P3/8/8/4K3 w - - 0 1" 3)"
chk "knight fork" f3e5 "$(best "4k3/8/8/4q3/8/5N2/8/4K3 w - - 0 1" 3)"

bookstats=$(printf 'book\nquit\n' | "$E")
chk "book lines valid" "1" "$(printf '%s\n' "$bookstats" | grep -c 'bad 0')"
chk "book contents" "1" \
    "$(printf '%s\n' "$bookstats" | grep -c '270 openings, 276 famous games, 308 own lines')"
chk "book corrections loaded" "1" "$(printf '%s\n' "$bookstats" | grep -c 'loaded 97')"
b1=$(book "" "")
chk "book first move" "1" \
    "$(printf '%s\n' e2e4 d2d4 g1f3 c2c4 b1c3 f2f4 | grep -qw "$b1" && echo 1 || echo 0)"
chk "book alien gambit" g5f7 \
    "$(book "" "moves e2e4 c7c6 d2d4 d7d5 b1c3 d5e4 c3e4 g8f6 e4g5 h7h6")"
chk "book martian gambit" g5e6 \
    "$(book "" "moves e2e4 c7c6 d2d4 d7d5 b1d2 d5e4 d2e4 c8f5 e4g5 f5g6 g1f3 h7h6")"

ob=$(printf 'setoption name OwnBook value false\nposition startpos\ngo depth 3\nquit\n' |
    "$E" | grep -c 'info depth 3')
chk "ownbook off searches" "1" "$ob"

sp=$(printf 'selfplay 10 5\nquit\n' | "$E" | tail -n 1 | cut -c1-12)
chk "self-play 10 games" "selfplay OK:" "$sp"

# Chess960: king on b1 between two rooks, Shredder-FEN castling rights.
n960=$(printf 'setoption name UCI_Chess960 value true\nposition fen k7/8/8/8/8/8/8/RK5R w AH - 0 1\ngo perft 3\nquit\n' |
    "$E" | awk '/Nodes searched/ {print $3}' | tail -n 1)
chk "chess960 perft 3" 1289 "$n960"

echo "size: $(wc -c < "$E") bytes"
echo "RESULT: OK=$ok FAIL=$fail"
[ "$fail" -eq 0 ]
