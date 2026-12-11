# CLAUDE.md

VChess: bitboard UCI chess engine, C++17, no dependencies beyond the standard library
(uses GCC/Clang intrinsics `__builtin_ctzll` / `__builtin_popcountll`).

## Layout

```
src/board.{h,cpp}     Position (bitboards, side, castling, ep, Zobrist hash), FEN parsing, make/undo
src/movegen.{h,cpp}   Attack tables, pseudo-legal + legal move gen, legal captures, perft
src/eval.{h,cpp}      Static evaluation (material, PSTs, king safety)
src/search.{h,cpp}    Iterative deepening, negamax alpha-beta, quiescence, transposition table
src/uci.{h,cpp}       UCI command loop, move <-> string conversion
src/main.cpp          Init (movegen, zobrist, TT) then uci_loop()
tests/uci_smoke.cmake CTest: pipes a UCI session into the engine, checks handshake + bestmove
tests/perft_tests.cpp CTest: perft (5 positions; pass --deep for Kiwipete depth 5), capture-gen, TT-abort and tactical tests
.github/workflows/ci.yml  Linux (g++, clang++) and Windows (MinGW64) build + ctest
```

CMake targets: `vchess_core` (static lib, all of `src/` except `main.cpp`), `chess_engine`
(the UCI binary), `vchess_tests` (the unit-test binary).

## Build and test

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release     # omit -G Ninja for Makefiles
cmake --build build
ctest --test-dir build --output-on-failure              # runs both tests below
ctest --test-dir build -R perft_tactical --output-on-failure   # one test
./build/vchess_tests                                    # run the test binary directly
./build/vchess_tests --deep                             # include Kiwipete depth 5 (193.7M nodes)
./build/chess_engine                                    # engine, speaks UCI on stdin/stdout
```

CTest tests: `uci_smoke_test`, `perft_tactical_tests`. Single-config generators default to
Release (`-O3`); a Debug build works but perft depth 5 is noticeably slower.

## UCI conventions

- stdout is the UCI channel and is unbuffered (`std::unitbuf`). Never print debug output to
  stdout from the engine; use stderr.
- Handled commands: `uci`, `isready`, `ucinewgame`, `position startpos|fen ... [moves ...]`,
  `go`, `stop`, `quit`. Anything else is silently ignored (no `setoption`).
- `go` reads only `movetime`, `wtime`, `btime` (side to move's clock / 30). Default 1000 ms,
  minimum 50 ms. `depth`, `infinite`, `nodes`, increments are not implemented.
- `position fen` expects all 6 FEN fields.
- Search is synchronous (single thread); `stop` just sets `search_stopped`.
- Output: `info depth N time T` per completed iteration, then `bestmove <from><to>[qrbn]`
  (`0000` if no move). Moves are long algebraic, promotion piece lowercase.

## Code conventions

- Squares are 0..63 with a1 = 0, h1 = 7, a8 = 56 (`rank * 8 + file`). `WHITE = 0`, `BLACK = 1`.
- Castling rights bitmask: K = 1, Q = 2, k = 4, q = 8. Castling is a two-square king move
  (e1g1 is 4 -> 6).
- `Move` is `{from, to, promo}`; `promo` is `'q' 'r' 'b' 'n'` or 0.
- `make_move` pushes a full `Position` snapshot onto the global `history`; `undo_move` pops it.
  The hash is recomputed from scratch after every move.
- `generate_legal_moves` = pseudo-legal moves filtered by make/undo + `is_in_check`.
- An aborted search (`search_stopped`) must return without writing to the TT or using the
  partial result.
- Keep `-Wall -Wextra` clean.

## Verification rules

- After touching `board.*` or `movegen.*`, run `vchess_tests`: perft is the ground truth for
  move generation across 5 positions (startpos depth 5 = 4,865,609; Kiwipete depth 4 = 4,085,603 / depth 5 = 193,690,690; Pos 3 depth 5 = 674,624; Pos 4 depth 5 = 15,833,292; Pos 5 depth 5 = 89,941,194).
- After touching `search.*`, check the TT-abort and tactical tests still pass.
