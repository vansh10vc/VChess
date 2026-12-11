#ifndef MOVEGEN_H
#define MOVEGEN_H

#include "board.h"

// Precomputed attack tables
extern uint64_t knight_attacks[64];
extern uint64_t king_attacks[64];
extern uint64_t pawn_attacks[2][64]; // Index 0 = White, Index 1 = Black
// Sliding Piece Generators (Calculated on the fly)
uint64_t get_rook_attacks(int sq, uint64_t occupancy);
uint64_t get_bishop_attacks(int sq, uint64_t occupancy);
uint64_t get_queen_attacks(int sq, uint64_t occupancy);

// Function to populate these tables at engine startup
void init_movegen();

// Helper to visualize a single bitboard (very useful for debugging!)
void print_bitboard(uint64_t bb);
std::vector<Move> generate_pseudo_moves(Position& pos);

bool is_square_attacked(Position& pos, int sq, int attacker_color);

bool is_in_check(Position& pos, int color);
std::vector<Move> generate_legal_moves(Position& pos);
std::vector<Move> generate_legal_captures(Position& pos);

// Recursive node counting function
uint64_t perft(Position& pos, int depth);

#endif