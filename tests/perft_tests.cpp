// Perft and tactical unit tests for VChess.
//
// Built as the `vchess_tests` target and registered with CTest as `perft_tactical_tests`.
// Exits with a non-zero status if any check fails.

#include "board.h"
#include "movegen.h"
#include "search.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {

int g_failures = 0;
int g_checks = 0;

#define CHECK(cond, msg)                                                         \
    do {                                                                         \
        ++g_checks;                                                              \
        if (!(cond)) {                                                           \
            ++g_failures;                                                        \
            std::cout << "  FAIL: " << msg << "  [" #cond "]  (" << __FILE__     \
                      << ":" << __LINE__ << ")\n";                               \
        }                                                                        \
    } while (0)

const char* const START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
const char* const KIWIPETE_FEN =
    "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1";
const char* const POS3_FEN = "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1";
const char* const POS4_FEN = "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1";
const char* const POS5_FEN = "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8";

std::string sq_name(int sq) {
    std::string s;
    s += static_cast<char>('a' + (sq % 8));
    s += static_cast<char>('1' + (sq / 8));
    return s;
}

std::string move_name(const Move& m) {
    std::string s = sq_name(m.from) + sq_name(m.to);
    if (m.promo) s += m.promo;
    return s;
}

bool contains(const std::vector<Move>& moves, const std::string& name) {
    return std::any_of(moves.begin(), moves.end(),
                       [&](const Move& m) { return move_name(m) == name; });
}

std::string join(const std::vector<Move>& moves) {
    std::ostringstream oss;
    for (const Move& m : moves) oss << move_name(m) << ' ';
    return oss.str();
}

struct PerftCase {
    int depth;
    uint64_t nodes;
};

void run_perft_suite(const char* label, const char* fen, const std::vector<PerftCase>& cases) {
    for (const PerftCase& c : cases) {
        Position pos;
        pos.load_fen(fen);
        const uint64_t before_hash = pos.hash;

        auto t0 = std::chrono::steady_clock::now();
        uint64_t got = perft(pos, c.depth);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                      std::chrono::steady_clock::now() - t0)
                      .count();

        std::cout << "  " << label << " depth " << c.depth << ": " << got << " (expected "
                  << c.nodes << ", " << ms << " ms)\n";
        CHECK(got == c.nodes, label << " perft(" << c.depth << ") = " << got << ", expected "
                                    << c.nodes);
        CHECK(pos.hash == before_hash, label << " hash changed after perft(" << c.depth << ")");
        CHECK(history.empty(), "history stack not empty after perft");
    }
}

// ---------------------------------------------------------------------------------------------
// Perft
// ---------------------------------------------------------------------------------------------
void test_perft_startpos() {
    std::cout << "[perft] startpos\n";
    run_perft_suite("startpos", START_FEN,
                    {{1, 20}, {2, 400}, {3, 8902}, {4, 197281}, {5, 4865609}});
}

void test_perft_kiwipete(bool deep) {
    std::cout << "[perft] Kiwipete\n";
    std::vector<PerftCase> cases = {{1, 48}, {2, 2039}, {3, 97862}, {4, 4085603}};
    if (deep) cases.push_back({5, 193690690});
    run_perft_suite("kiwipete", KIWIPETE_FEN, cases);
}

void test_perft_extra_positions() {
    std::cout << "[perft] Position 3 (endgame pins & en passant)\n";
    run_perft_suite("pos3", POS3_FEN,
                    {{1, 14}, {2, 191}, {3, 2812}, {4, 43238}, {5, 674624}});

    std::cout << "[perft] Position 4 (promotions & castling)\n";
    run_perft_suite("pos4", POS4_FEN,
                    {{1, 6}, {2, 264}, {3, 9467}, {4, 422333}, {5, 15833292}});

    std::cout << "[perft] Position 5 (mixed promotions & castling)\n";
    run_perft_suite("pos5", POS5_FEN,
                    {{1, 44}, {2, 1486}, {3, 62379}, {4, 2103487}, {5, 89941194}});
}

// ---------------------------------------------------------------------------------------------
// Capture generation (used by quiescence search)
// ---------------------------------------------------------------------------------------------
void test_captures_ignore_quiet_moves_onto_ep_square() {
    std::cout << "[captures] non-pawn move onto ep_square is not a capture\n";
    // White just played e2-e4, so ep_square = e3. The black knight on g4 can *quietly* move to
    // e3; its only captures are Nxf2 and Nxh2.
    Position pos;
    pos.load_fen("rnbqkb1r/pppppppp/8/8/4P1n1/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 1");
    CHECK(pos.ep_square == 20, "ep_square should be e3 (20), got " << pos.ep_square);

    std::vector<Move> legal = generate_legal_moves(pos);
    std::vector<Move> caps = generate_legal_captures(pos);
    CHECK(contains(legal, "g4e3"), "Ng4-e3 should be a legal quiet move");
    CHECK(!contains(caps, "g4e3"), "Ng4-e3 is quiet and must not be a capture: " << join(caps));
    CHECK(contains(caps, "g4f2"), "Nxf2 missing from captures");
    CHECK(contains(caps, "g4h2"), "Nxh2 missing from captures");
    CHECK(caps.size() == 2, "expected exactly 2 captures, got " << caps.size() << ": "
                                                                 << join(caps));
}

void test_captures_include_real_en_passant() {
    std::cout << "[captures] genuine en passant is still a capture\n";
    // White just played e2-e4 next to a black pawn on d4: ...dxe3 e.p. is legal.
    Position pos;
    pos.load_fen("rnbqkbnr/ppp1pppp/8/8/3pP3/8/PPPP1PPP/RNBQKBNR b KQkq e3 0 3");
    std::vector<Move> caps = generate_legal_captures(pos);
    CHECK(contains(caps, "d4e3"), "en passant d4xe3 missing from captures: " << join(caps));
    CHECK(caps.size() == 1, "expected exactly 1 capture, got " << caps.size());
}

void test_captures_subset_of_legal_moves() {
    std::cout << "[captures] every capture is a legal move landing on an enemy piece / ep\n";
    for (const char* fen : {START_FEN, KIWIPETE_FEN}) {
        Position pos;
        pos.load_fen(fen);
        std::vector<Move> legal = generate_legal_moves(pos);
        std::vector<Move> caps = generate_legal_captures(pos);
        const int us = pos.side_to_move;
        for (const Move& m : caps) {
            const bool enemy_target = test_bit(pos.occupied[us ^ 1], m.to);
            const bool ep = m.to == pos.ep_square && test_bit(pos.pawns[us], m.from);
            CHECK(enemy_target || ep, "bad capture " << move_name(m));
            CHECK(contains(legal, move_name(m)), "capture not legal: " << move_name(m));
        }
    }
    Position kiwi;
    kiwi.load_fen(KIWIPETE_FEN);
    CHECK(generate_legal_captures(kiwi).size() == 8, "Kiwipete has 8 legal captures, got "
                                                         << generate_legal_captures(kiwi).size());
}

// ---------------------------------------------------------------------------------------------
// Search
// ---------------------------------------------------------------------------------------------
void clear_tt_for_test() {
    for (int i = 0; i < TT_SIZE; i++) tt[i] = {0, 0, 0, 0, {0, 0}};
}

void test_tt_not_written_when_search_stopped() {
    std::cout << "[search] aborted search must not write to the transposition table\n";
    clear_tt_for_test();

    Position pos;
    pos.load_fen(START_FEN);

    // Force a time-out on the very next 2048-node boundary: the root node is counted as 2047
    // (no check), its first child hits 2048, calls check_time(), and sets search_stopped.
    search_stopped = false;
    search_start_time = 0;  // elapsed time since "epoch" is enormous
    search_time_limit = 1;
    nodes_searched = 2046;

    alpha_beta(pos, 3, -INFINITY_SCORE, INFINITY_SCORE, 0);
    CHECK(search_stopped, "test setup failed: search was not aborted");

    int written = 0;
    for (int i = 0; i < TT_SIZE; i++) {
        if (tt[i].hash != 0) written++;
    }
    CHECK(written == 0, written << " TT entries were written by an aborted search");

    search_stopped = false;
    search_time_limit = 0;
    nodes_searched = 0;
    clear_tt_for_test();
}

Move best_move_for(const char* fen, int ms) {
    Position pos;
    pos.load_fen(fen);
    // search_iterative prints "info depth ..." lines; keep the test log quiet.
    std::streambuf* old = std::cout.rdbuf(nullptr);
    Move best = search_iterative(pos, ms);
    std::cout.rdbuf(old);
    CHECK(history.empty(), "history stack not empty after search");
    return best;
}

void expect_best(const char* label, const char* fen, const char* expected) {
    Move best = best_move_for(fen, 300);
    CHECK(move_name(best) == expected,
          label << ": expected " << expected << ", got " << move_name(best));
    std::cout << "  " << label << ": " << move_name(best) << " (expected " << expected << ")\n";
}

void test_tactics() {
    std::cout << "[search] tactics\n";
    clear_tt_for_test();
    expect_best("white back-rank mate in 1", "6k1/5ppp/8/8/8/8/8/R3K3 w - - 0 1", "a1a8");
    clear_tt_for_test();
    expect_best("black back-rank mate in 1", "r3k3/8/8/8/8/8/5PPP/6K1 b - - 0 1", "a8a1");
    clear_tt_for_test();
    expect_best("win hanging queen", "4k3/8/8/3q4/8/8/8/3RK3 w - - 0 1", "d1d5");
    clear_tt_for_test();
    expect_best("promote to queen", "8/P6k/8/8/8/8/8/K7 w - - 0 1", "a7a8q");
}

void test_mate_and_stalemate_scores() {
    std::cout << "[search] mate / stalemate scoring\n";
    clear_tt_for_test();
    search_stopped = false;
    search_time_limit = 0;

    Position mated;  // Black is checkmated (back-rank mate already on the board).
    mated.load_fen("R5k1/5ppp/8/8/8/8/8/4K3 b - - 0 1");
    CHECK(generate_legal_moves(mated).empty(), "position should have no legal moves");
    CHECK(alpha_beta(mated, 1, -INFINITY_SCORE, INFINITY_SCORE, 0) == -MATE_SCORE,
          "checkmated side should score -MATE_SCORE at ply 0");

    Position stale;  // Black to move, no legal moves, not in check.
    stale.load_fen("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1");
    CHECK(generate_legal_moves(stale).empty(), "stalemate position should have no legal moves");
    CHECK(!is_in_check(stale, BLACK), "stalemate position must not be check");
    CHECK(alpha_beta(stale, 1, -INFINITY_SCORE, INFINITY_SCORE, 0) == 0,
          "stalemate should score 0");
    clear_tt_for_test();
}

}  // namespace

int main(int argc, char** argv) {
    bool deep = false;
    for (int i = 1; i < argc; i++) {
        if (std::string(argv[i]) == "--deep") deep = true;
    }

    init_movegen();
    init_zobrist();
    init_tt();

    test_perft_startpos();
    test_perft_kiwipete(deep);
    test_perft_extra_positions();
    test_captures_ignore_quiet_moves_onto_ep_square();
    test_captures_include_real_en_passant();
    test_captures_subset_of_legal_moves();
    test_tt_not_written_when_search_stopped();
    test_tactics();
    test_mate_and_stalemate_scores();

    std::cout << "\n" << g_checks << " checks, " << g_failures << " failure(s)\n";
    return g_failures == 0 ? 0 : 1;
}
