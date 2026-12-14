#!/usr/bin/env python3
"""Compare Compact256 perft with python-chess on Chess960 positions.

Usage:
    python tests/chess960_perft.py ./compact256
    python tests/chess960_perft.py ./compact256 --fast

Requires python-chess (pip install chess).  The engine is driven over UCI and
all positions are sent as Shredder FENs, so X-FEN/Shredder-FEN parsing, the
Chess960 castling generator, make/unmake and attack detection are exercised.
"""

import random
import subprocess
import sys

import chess

ENG = sys.argv[1] if len(sys.argv) > 1 else "./compact256"
FAST = "--fast" in sys.argv

proc = subprocess.Popen(
    [ENG], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1
)


def send(cmd):
    proc.stdin.write(cmd + "\n")
    proc.stdin.flush()


def read_until(prefix):
    lines = []
    while True:
        line = proc.stdout.readline()
        if not line:
            break
        lines.append(line.rstrip())
        if line.startswith(prefix):
            break
    return lines


def engine_perft(fen, depth):
    send("position fen " + fen)
    send("go perft %d" % depth)
    for line in read_until("Speed:"):
        if line.startswith("Nodes searched:"):
            return int(line.split()[2])
    raise RuntimeError("no perft result for " + fen)


def py_perft(board, depth):
    if depth == 0:
        return 1
    total = 0
    for move in board.legal_moves:
        board.push(move)
        total += py_perft(board, depth - 1)
        board.pop()
    return total


fails = []
tested = 0


def check(board, depth, tag=""):
    global tested
    fen = board.shredder_fen()
    expected = py_perft(board, depth)
    got = engine_perft(fen, depth)
    tested += 1
    if expected != got:
        fails.append((tag, fen, depth, expected, got))
        print("FAIL", tag, fen, "depth", depth, "expected", expected, "got", got, flush=True)


# 1) every start position at depth 1, and a sample at depth 2
for index in range(960):
    board = chess.Board.from_chess960_pos(index)
    check(board, 1, "start%d" % index)
    if index % 4 == 0:
        check(board, 2, "start%d" % index)

# 2) bare king + rooks, which forces castling decisions
step = 20 if FAST else 3
for index in range(0, 960, step):
    board = chess.Board.from_chess960_pos(index)
    for square in chess.SQUARES:
        piece = board.piece_at(square)
        if piece and square // 8 in (0, 7) and piece.piece_type not in (chess.KING, chess.ROOK):
            board.remove_piece_at(square)
        if piece and piece.piece_type == chess.PAWN:
            board.remove_piece_at(square)
    check(board, 1, "bare%d" % index)
    check(board, 2, "bare%d" % index)
    if index % 9 == 0:
        check(board, 3, "bare%d" % index)

# 3) random playout positions
random.seed(12345)
for index in range(0, 960, 40):
    board = chess.Board.from_chess960_pos(index)
    for ply in range(30):
        moves = list(board.legal_moves)
        if not moves:
            break
        board.push(random.choice(moves))
        if ply % 7 == 6:
            check(board, 2, "play%d" % index)

# 4) positions right after castling
for index in range(0, 960, 7):
    board = chess.Board.from_chess960_pos(index)
    for square in chess.SQUARES:
        piece = board.piece_at(square)
        if piece and piece.piece_type == chess.PAWN:
            board.remove_piece_at(square)
        if piece and square // 8 in (0, 7) and piece.piece_type not in (chess.KING, chess.ROOK):
            board.remove_piece_at(square)
    for move in [m for m in board.legal_moves if board.is_castling(m)][:2]:
        board.push(move)
        check(board, 2, "aftercastle%d" % index)
        board.pop()

# 5) hand-made corner cases (king between rooks, discovered check, ...)
specials = [
    "k7/8/8/8/8/8/8/rRK5 w B - 0 1",     # rook b1 blocks the a1 rook: no O-O-O
    "k7/8/8/8/8/8/8/1RK5 w B - 0 1",     # king c1 stays, rook b1 -> d1
    "k7/8/8/8/8/8/8/5RKR w FH - 0 1",    # king g1, rooks f1/h1
    "k7/8/8/8/8/8/8/RK5R w AH - 0 1",    # king b1, corner rooks
    "k7/8/8/8/8/8/8/R1K4R w AH - 0 1",   # king c1
    "7k/8/8/8/8/8/8/1R2K2R w BH - 0 1",  # standard-like files, no castling rights
]
for fen in specials:
    board = chess.Board(fen, chess960=True)
    for depth in (1, 2, 3):
        check(board, depth, "special")

send("quit")
proc.wait()

print("tested", tested, "positions,", len(fails), "failures")
for failure in fails[:20]:
    print(failure)
sys.exit(1 if fails else 0)
