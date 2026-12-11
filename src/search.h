#ifndef SEARCH_H
#define SEARCH_H

#include "board.h"
#include "movegen.h"

const int INFINITY_SCORE = 30000;
const int MATE_SCORE = 29000;

// Transposition Table Flags
const int TT_EXACT = 0;        // The exact score of the position
const int TT_LOWER_BOUND = 1;  // A beta cutoff occurred (the score is at LEAST this high)
const int TT_UPPER_BOUND = 2;  // All moves failed to beat alpha (the score is at MOST this high)

// The Memory Cell
struct TTEntry {
    uint64_t hash;     // The unique Zobrist hash of the board
    int depth;         // How deep we searched to get this score
    int score;         // The evaluation score
    int flag;          // EXACT, LOWER, or UPPER bound
    Move best_move;    // The best move found in this position
};

const int TT_SIZE = 1 << 22; 
extern TTEntry* tt;

// Search control globals
extern bool search_stopped;
extern long long search_start_time;
extern int search_time_limit;
extern int nodes_searched;

void check_time();  // Periodically check if time is up

// Initialization function
void init_tt();

int evaluate(Position& pos);

// The core search algorithm
int alpha_beta(Position& pos, int depth, int alpha, int beta, int ply);

Move search_root(Position& pos, int depth);

// The time-managed search loop
Move search_iterative(Position& pos, int time_ms);

#endif