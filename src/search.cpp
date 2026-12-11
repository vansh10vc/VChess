#include "search.h"
#include "eval.h"
#include <algorithm>
#include <chrono>
#include <iostream>

// Allocate the global table pointer
TTEntry* tt = nullptr;

// Search control globals
bool search_stopped = false;
long long search_start_time = 0;
int search_time_limit = 0;
int nodes_searched = 0;

// Helper to grab the exact system time in milliseconds
long long get_time_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
}

// Called every 2048 nodes to see if we've run out of time
void check_time() {
    if (search_time_limit > 0 && (get_time_ms() - search_start_time) >= search_time_limit) {
        search_stopped = true;
    }
}

void init_tt() {
    if (tt == nullptr) {
        // The trailing () value-initializes (zeroes) all 4 million structs;
        // plain `new T[n]` would leave a POD struct's members indeterminate.
        tt = new TTEntry[TT_SIZE](); 
    }
}

int get_piece_value(Position& pos, int sq);
int score_move(Position& pos, Move m, Move tt_move);

// Tactical Overtime: Only evaluates captures until the board is quiet
int quiescence(Position& pos, int alpha, int beta) {
    // Bail out if time is up
    nodes_searched++;
    if ((nodes_searched & 2047) == 0) check_time();
    if (search_stopped) return 0;

    // What is the score if we do absolutely nothing?
    int stand_pat = evaluate(pos); 
    
    // If doing nothing is already crushing the enemy, prune the branch!
    if (stand_pat >= beta) {
        return beta;
    }
    // If doing nothing is our new best worst-case scenario, raise the floor
    if (stand_pat > alpha) {
        alpha = stand_pat;
    }

    // Generate ONLY captures
    std::vector<Move> captures = generate_legal_captures(pos);
    Move empty_tt = {0, 0};
    std::sort(captures.begin(), captures.end(), [&](const Move& a, const Move& b) {
        return score_move(pos, a, empty_tt) > score_move(pos, b, empty_tt);
    });

    for (Move m : captures) {
        pos.make_move(m);
        
        // Go one move deeper into the capture chain (Negamax style)
        int score = -quiescence(pos, -beta, -alpha);
        
        pos.undo_move();

        if (search_stopped) return 0;

        // Alpha-Beta Pruning Logic
        if (score >= beta) {
            return beta; 
        }
        if (score > alpha) {
            alpha = score;
        }
    }

    return alpha;
}

// Returns a basic value for MVV-LVA scoring (P=1, N=2, B=3, R=4, Q=5)
int get_piece_value(Position& pos, int sq) {
    if (test_bit(pos.pawns[0] | pos.pawns[1], sq)) return 1;
    if (test_bit(pos.knights[0] | pos.knights[1], sq)) return 2;
    if (test_bit(pos.bishops[0] | pos.bishops[1], sq)) return 3;
    if (test_bit(pos.rooks[0] | pos.rooks[1], sq)) return 4;
    if (test_bit(pos.queens[0] | pos.queens[1], sq)) return 5;
    return 0; // Empty square or King
}

// Scores a move so we can sort them before searching
int score_move(Position& pos, Move m, Move tt_move) {
    // Priority 1: The TT Best Move from a previous search
    if (m.from == tt_move.from && m.to == tt_move.to) {
        return 10000000; 
    }

    // Priority 2: MVV-LVA Captures
    int target_val = get_piece_value(pos, m.to);
    if (target_val > 0) { 
        int attacker_val = get_piece_value(pos, m.from);
        return (target_val * 100) - attacker_val; 
    }

    // Priority 3: Quiet moves
    return 0; 
}

int alpha_beta(Position& pos, int depth, int alpha, int beta, int ply) {
    // 0. Base Cases
    nodes_searched++;
    if ((nodes_searched & 2047) == 0) check_time();
    if (search_stopped) return 0;

    if (depth == 0) return quiescence(pos, alpha, beta);

    // ==========================================
    // 1. TT LOOKUP (Read from Memory)
    // ==========================================
    int original_alpha = alpha;
    uint64_t hash = pos.hash; // We use the Zobrist hash of the current board
    int tt_index = hash % TT_SIZE;
    TTEntry entry = tt[tt_index];

    // If the hash matches AND we previously searched this at least this deep:
    if (entry.hash == hash && entry.depth >= depth) {
        if (entry.flag == TT_EXACT) return entry.score;
        if (entry.flag == TT_LOWER_BOUND) alpha = std::max(alpha, entry.score);
        if (entry.flag == TT_UPPER_BOUND) beta = std::min(beta, entry.score);
        
        // If our memory tightened the bounds so much that they overlap, prune instantly!
        if (alpha >= beta) return entry.score;
    }

    // ==========================================
    // 2. SEARCH THE POSITION
    // ==========================================
    std::vector<Move> moves = generate_legal_moves(pos);
    // Score and sort the moves (Highest score first)
    std::sort(moves.begin(), moves.end(), [&](const Move& a, const Move& b) {return score_move(pos, a, entry.best_move) > score_move(pos, b, entry.best_move);});
    
    if (moves.empty()) {
        if (is_in_check(pos, pos.side_to_move)) return -MATE_SCORE + ply;
        return 0; // Stalemate
    }

    int best_score = -INFINITY_SCORE;
    Move best_move = {0, 0};

    for (Move m : moves) {
        pos.make_move(m);
        int score = -alpha_beta(pos, depth - 1, -beta, -alpha, ply + 1);
        pos.undo_move();

        if (search_stopped) break;  // Abort mid-search

        if (score > best_score) {
            best_score = score;
            best_move = m;
        }

        if (score > alpha) {
            alpha = score;
        }

        // Alpha-Beta Pruning: Break the loop, but DON'T return yet! We must save to TT.
        if (alpha >= beta) {
            break; 
        }
    }

    // If the clock ran out mid-search, best_score is only a partial result (it can still be
    // -INFINITY_SCORE). Never let it reach the transposition table.
    if (search_stopped) return 0;

    // ==========================================
    // 3. TT STORE (Write to Memory)
    // ==========================================
    int tt_flag = TT_EXACT;
    if (best_score <= original_alpha) {
        tt_flag = TT_UPPER_BOUND; // We failed to raise alpha
    } else if (best_score >= beta) {
        tt_flag = TT_LOWER_BOUND; // We caused a beta cutoff
    }

    // Always-replace policy: just overwrite whatever was there before
    tt[tt_index] = {hash, depth, best_score, tt_flag, best_move};

    return best_score;
}

Move search_root(Position& pos, int depth) {
    std::vector<Move> moves = generate_legal_moves(pos);
    if (moves.empty()) return {0, 0};

    Move empty_tt = {0, 0}; // Root doesn't have a TT entry pre-loaded in this loop
    std::sort(moves.begin(), moves.end(), [&](const Move& a, const Move& b) {return score_move(pos, a, empty_tt) > score_move(pos, b, empty_tt);});

    Move best_move = moves[0]; // A fallback dummy move
    int best_score = -INFINITY_SCORE; // Start at the absolute bottom

    for (Move m : moves) {
        pos.make_move(m);
        
        // Call our Negamax brain to evaluate this timeline!
        // Notice we pass ply = 1, since this root loop counts as ply 0.
        int score = -alpha_beta(pos, depth - 1, -INFINITY_SCORE, INFINITY_SCORE, 1);
        
        pos.undo_move();

        if (search_stopped) break;  // Abort mid-search

        // If this timeline scored higher than our previous best, save the move!
        if (score > best_score) {
            best_score = score;
            best_move = m;
        }
    }

    return best_move;
}

// The Iterative Deepening Loop
Move search_iterative(Position& pos, int time_ms) {
    search_start_time = get_time_ms();
    search_time_limit = time_ms;
    search_stopped = false;
    nodes_searched = 0;

    Move best_move = {0, 0};

    // Keep going deeper until we hit max depth or run out of time
    for (int depth = 1; depth <= 64; depth++) {
        
        long long current_time = get_time_ms();
        // If we have used more than 70% of our time, do not start the next depth!
        if ((current_time - search_start_time) > (time_ms * 0.7)) {
            break; 
        }

        // Search the current depth
        Move current_best = search_root(pos, depth);

        // Only use the result if the search completed without being aborted
        if (search_stopped) {
            // If we aborted during depth 1, we must fall back to whatever best move we found so far
            if (depth == 1 && current_best.from != 0) {
                best_move = current_best;
            }
            break;
        }

        best_move = current_best;

        // Print our progress to the terminal (This mimics standard UCI protocol!)
        std::cout << "info depth " << depth 
                  << " time " << (get_time_ms() - search_start_time)
                  << std::endl;
    }

    return best_move;
}