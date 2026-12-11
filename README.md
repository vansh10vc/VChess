# VChess

[![CI](https://github.com/vansh10vc/VChess/actions/workflows/ci.yml/badge.svg)](https://github.com/vansh10vc/VChess/actions/workflows/ci.yml)
[![C++17](https://img.shields.io/badge/C%2B%2B-17-blue.svg)](https://en.cppreference.com/w/cpp/17)
[![License: MIT](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

**VChess** is a bitboard-based chess engine written from scratch in modern **C++17**, implementing the **Universal Chess Interface (UCI)** protocol. Designed around clean modular separation between board state, move generation, alpha-beta search, and static evaluation, VChess runs standalone from the terminal or plugs directly into standard chess GUIs such as CuteChess, Arena, and BanksiaGUI.

---

## Architecture

```mermaid
flowchart LR
    GUI["UCI GUI / CLI (stdin/stdout)"] <--> UCI["uci.cpp\nUCI Protocol Loop"]
    UCI --> POS["board.cpp / board.h\nBitboards & Zobrist Hash"]
    UCI --> SEARCH["search.cpp / search.h\nIterative Deepening & Alpha-Beta"]
    SEARCH --> MOVEGEN["movegen.cpp / movegen.h\nAttack Tables & Legal Move Gen"]
    SEARCH --> EVAL["eval.cpp / eval.h\nMaterial, PST & King Safety"]
    SEARCH --> TT["Transposition Table\n4M Entries (2^22)"]
    MOVEGEN --> POS
    EVAL --> POS
```

### Core Subsystems

| Module | Files | Responsibilities |
| :--- | :--- | :--- |
| **Board & State** | [`src/board.h`](src/board.h), [`src/board.cpp`](src/board.cpp) | 12 piece-color `uint64_t` bitboards, aggregate occupancy masks, deterministic 64-bit Zobrist hashing, FEN parsing, `make_move` / `undo_move` state management |
| **Move Generation** | [`src/movegen.h`](src/movegen.h), [`src/movegen.cpp`](src/movegen.cpp) | Precomputed knight, king, and pawn attack tables; ray-casted sliding piece attacks; castling, en passant, promotions, legal move filtering, and `perft` |
| **Search** | [`src/search.h`](src/search.h), [`src/search.cpp`](src/search.cpp) | Iterative deepening (`1..64` ply), Negamax Alpha-Beta, quiescence search, TT + MVV-LVA move ordering, 4M-entry Transposition Table, and time control |
| **Evaluation** | [`src/eval.h`](src/eval.h), [`src/eval.cpp`](src/eval.cpp) | Centipawn material balance, piece-square tables with bitwise vertical mirroring (`sq ^ 56`), open/semi-open king file penalties, and pawn shield bonuses |
| **UCI Interface** | [`src/uci.h`](src/uci.h), [`src/uci.cpp`](src/uci.cpp) | Unbuffered UCI command loop (`uci`, `isready`, `ucinewgame`, `position`, `go`, `stop`, `quit`) and move string serialization |

---

## Technical Highlights

- **64-Bit Bitboard Core (12 State Layers)**: Tracks pawns, knights, bishops, rooks, queens, and kings per color alongside `occupied[2]` and `all_occ` occupancy masks, using `__builtin_ctzll` (`pop_lsb`) and `__builtin_popcountll` for fast bit scanning and counting.
- **$O(1)$ Attack Lookups & Ray-Cast Move Generation**: Uses precomputed 64-square lookup tables for knights, kings, and directional pawn captures alongside ray-cast sliding attack generators for bishops, rooks, and queens, with full legality filtering for castling, en passant, and promotions.
- **Zobrist Hashing & Transposition Table**: Computes 64-bit position keys (`std::mt19937_64`) over piece placements, side to move, 16 castling configurations, and 8 en passant files. Stores `TT_EXACT`, `TT_LOWER_BOUND`, and `TT_UPPER_BOUND` entries in a `2^22`-slot (`4,194,304`-entry) always-replace Transposition Table.
- **Search & Tactical Horizon Control**:
  - **Iterative Deepening** (`1..64` ply) with a 70% soft time-budget threshold before starting a new iteration and periodic time checks every 2,048 nodes.
  - **Negamax Alpha-Beta & Quiescence Search** with stand-pat evaluation and capture-only extensions to avoid tactical horizon artifacts.
  - **Move Ordering** prioritizing TT hash moves followed by **MVV-LVA** (Most Valuable Victim – Least Valuable Attacker) capture scoring.
  - **Mate-Distance Scoring** (`MATE_SCORE - ply`) so shorter mates are preferred over longer ones.
- **Static Evaluation**:
  - Standard centipawn material weights (`P=100`, `N=320`, `B=330`, `R=500`, `Q=900`).
  - Piece-Square Tables (PSTs) for all 6 piece types, mirrored for Black via `sq ^ 56`.
  - King Safety heuristics penalizing semi-open (`-30 cp`) and fully open (`-50 cp`) king files while rewarding pawn shields (`+10 cp` per friendly pawn on the king and adjacent files).

---

## Getting Started

### Prerequisites

- **C++17 compiler**: GCC (`g++`) or Clang (`clang++`) *(uses GCC/Clang bit intrinsics `__builtin_ctzll` / `__builtin_popcountll`)*
- **CMake** `>= 3.16`
- **Ninja** or **Make** (optional, any CMake generator works)

### Build (Release)

CMake defaults to `Release` (`-O3`) for single-config generators:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

Or with Ninja:

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

### Run Tests

Two CTest tests are registered:

| Test | What it checks |
| :--- | :--- |
| `uci_smoke_test` | Engine startup, UCI handshake, position setup, and a `bestmove` reply |
| `perft_tactical_tests` | Perft node counts, capture generation, aborted-search TT safety, mate/stalemate scoring, and tactical best-move checks (`tests/perft_tests.cpp`) |

```bash
ctest --test-dir build --output-on-failure
ctest --test-dir build -R perft_tactical --output-on-failure   # just the perft/tactics suite
./build/vchess_tests                                           # or run the test binary directly
./build/vchess_tests --deep                                    # include Kiwipete depth 5 (193.7M nodes)
```

---

## Verification

Move generation is verified against published Perft reference node counts up to **depth 5 across 5 standard positions** (covering promotions, castling, en passant, discovered checks, and endgame pins). Every row matches its exact reference value:

| Position | Depth | Nodes | In Default CTest |
| :--- | :---: | ---: | :---: |
| Start position | 1–5 | 20 / 400 / 8,902 / 197,281 / **4,865,609** | yes |
| Kiwipete¹ | 1–4 | 48 / 2,039 / 97,862 / **4,085,603** | yes |
| Kiwipete¹ | 5 | **193,690,690** | `--deep` (~17 s) |
| Position 3² (pins & en passant) | 1–5 | 14 / 191 / 2,812 / 43,238 / **674,624** | yes |
| Position 4³ (promotions & castling) | 1–5 | 6 / 264 / 9,467 / 422,333 / **15,833,292** | yes |
| Position 5⁴ (mixed promotions & castling) | 1–5 | 44 / 1,486 / 62,379 / 2,103,487 / **89,941,194** | yes |

<details>
<summary>Test position FENs</summary>

1. **Kiwipete**: `r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1`
2. **Position 3**: `8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1`
3. **Position 4**: `r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1`
4. **Position 5**: `rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8`

</details>

The same `vchess_tests` binary also checks that non-pawn moves onto `ep_square` are not treated as captures, that a search aborted by the clock never writes partial scores to the transposition table, that checkmate and stalemate score correctly, and that search finds tactical one-move wins (back-rank mates for both colors, hanging queen capture, and queen promotion).

### Built and verified with Claude

Claude (Anthropic) added `tests/perft_tests.cpp`, `CLAUDE.md`, and the `vchess_core` / `vchess_tests` CMake wiring, and fixed three issues exposed by the tests:

- `search.cpp`: an alpha-beta node interrupted by the clock previously still wrote its partial score to the transposition table. Aborted nodes now return before the TT store.
- `movegen.cpp`: `generate_legal_captures` previously counted any move onto `ep_square` as a capture, so quiet non-pawn moves onto that empty square were searched in quiescence. Only diagonal pawn moves onto `ep_square` now count.
- `board.cpp`: fixed three `-Wsign-compare` warnings in `load_fen` (`size_t` index), added explicit `<cctype>`/`<cstdlib>` includes, and value-initialized the TT (`new TTEntry[TT_SIZE]()`).

**Check results**: All **115 checks** in `vchess_tests --deep` (and both CTest targets `uci_smoke_test` and `perft_tactical_tests`) pass in Release (`-O3 -Wall -Wextra`) with zero compiler warnings.

---

## Usage (UCI Protocol)

Run the compiled binary directly (`./build/chess_engine` on Linux/macOS or `.\build\chess_engine.exe` on Windows) and communicate over standard input/output:

```text
uci
id name VChess
id author Vansh
uciok
isready
readyok
position startpos
go movetime 1000
info depth 1 time 0
info depth 2 time 1
info depth 3 time 6
info depth 4 time 18
info depth 5 time 221
info depth 6 time 920
bestmove g1f3
quit
```

### Supported UCI Commands

- `uci` — Identify engine (`VChess`) and confirm UCI readiness (`uciok`).
- `isready` — Confirm initialization (`readyok`).
- `ucinewgame` — Clear the Transposition Table and reset to the starting position.
- `position startpos [moves ...]` — Load the standard starting position and apply a sequence of algebraic moves.
- `position fen <6-part FEN> [moves ...]` — Load an arbitrary FEN position and optionally replay moves.
- `go movetime <ms>` / `go wtime <ms> btime <ms>` — Search for a fixed duration or allocate `1/30` of remaining clock time (minimum `50 ms`).
- `stop` / `quit` — Signal search termination or exit the engine process.

### Connecting to a Chess GUI

Add the compiled `chess_engine` binary as a **UCI engine** in any compatible GUI:
- [CuteChess](https://cutechess.com/)
- [BanksiaGUI](https://banksiagui.com/)
- [Arena Chess GUI](http://www.playwitharena.de/)

---

## Project Structure

```text
chess-engine/
├── .github/
│   └── workflows/
│       └── ci.yml          # Linux (GCC/Clang) & Windows (MinGW64) CI pipeline
├── src/
│   ├── board.h / board.cpp # Bitboards, Zobrist hashing, FEN & make/undo move
│   ├── movegen.h / .cpp    # Attack tables, sliding rays, legal movegen & perft
│   ├── eval.h / eval.cpp   # Material, piece-square tables & king safety
│   ├── search.h / .cpp     # Iterative deepening, alpha-beta, quiescence & TT
│   ├── uci.h / uci.cpp     # UCI protocol loop & move serialization
│   └── main.cpp            # Engine entry point
├── tests/
│   ├── uci_smoke.cmake     # Automated CTest UCI handshake & search smoke check
│   └── perft_tests.cpp     # Perft, capture-gen, TT-abort & tactical unit tests
├── CLAUDE.md               # Repo notes for AI coding assistants (layout, build, UCI conventions)
├── .clang-format           # C++17 formatting rules
├── .gitignore              # Excludes build outputs, IDE caches, and binaries
├── CMakeLists.txt          # CMake 3.16+ build & CTest configuration
└── LICENSE                 # MIT License
```

---

## Roadmap

Planned engineering milestones for future releases:
- [ ] **Magic Bitboards** for $O(1)$ sliding piece attack lookups
- [x] **Perft & Tactical Test Suite** covering 5 standard Perft positions to depth 5, capture generation, TT-abort safety, and tactical mate checks
- [ ] **Search Enhancements**: Killer & history heuristics, Null Move Pruning, Late Move Reductions (LMR), and PV reporting
- [ ] **Draw Detection**: Threefold repetition and 50-move rule handling
- [ ] **Tapered Evaluation**: Middlegame/endgame phase interpolation and passed-pawn scoring

---

## License

This project is licensed under the MIT License — see [LICENSE](LICENSE) for details.
