#!/usr/bin/env python3
"""Play short Chess960 games with Compact256 on both sides.

Usage:
    python tests/chess960_play.py ./compact256 [depth]

python-chess enables the UCI_Chess960 option automatically for 960 boards and
checks every bestmove the engine returns, so this is an end-to-end test of the
castling move encoding (king-to-rook in 960 mode) and of the option itself.
"""

import sys

import chess
import chess.engine

ENGINE = sys.argv[1] if len(sys.argv) > 1 else "./compact256"
DEPTH = int(sys.argv[2]) if len(sys.argv) > 2 else 5
PLIES = 30

engine = chess.engine.SimpleEngine.popen_uci(ENGINE)
engine.configure({"OwnBook": False})

failures = 0
castles = 0
games = 0

for index in (0, 17, 128, 342, 518, 777, 959):
    board = chess.Board.from_chess960_pos(index)
    games += 1
    for ply in range(PLIES):
        if board.is_game_over():
            break
        move = engine.play(board, chess.engine.Limit(depth=DEPTH)).move
        if move not in board.legal_moves:
            print("ILLEGAL", index, ply, move, board.fen())
            failures += 1
            break
        if board.is_castling(move):
            castles += 1
        board.push(move)
    else:
        continue

engine.quit()
print("games", games, "castles", castles, "illegal moves", failures)
sys.exit(1 if failures else 0)
