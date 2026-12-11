#ifndef BOARD_H
#define BOARD_H

#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

// Constants for sides
const int WHITE = 0;
const int BLACK = 1;

const uint64_t RANK_1 = 255ULL;
const uint64_t RANK_2 = RANK_1 << 8;
const uint64_t RANK_3 = RANK_1 << 16;
const uint64_t RANK_4 = RANK_1 << 24;
const uint64_t RANK_5 = RANK_1 << 32;

// Core Bitwise Operations
inline void set_bit(uint64_t& bb, int sq) { bb |= (1ULL << sq); }
inline void clear_bit(uint64_t& bb, int sq) { bb &= ~(1ULL << sq); }
inline bool test_bit(uint64_t bb, int sq) { return bb & (1ULL << sq); }

// _builtin_ctzll instantly finds the index of the first '1' bit
inline int pop_lsb(uint64_t& bb) {
    int lsb = __builtin_ctzll(bb);
    bb &= bb - 1; // Clear the lowest set bit
    return lsb;
}

struct Move {
    int from;
    int to;
    char promo = 0; // 'q', 'r', 'b', 'n' or 0 if not a promotion
};

struct Position {
    // 1. Piece Bitboards
    uint64_t pawns[2] = {0, 0};
    uint64_t knights[2] = {0, 0};
    uint64_t bishops[2] = {0, 0};
    uint64_t rooks[2] = {0, 0};
    uint64_t queens[2] = {0, 0};
    uint64_t kings[2] = {0, 0};

    // 2. Occupancy Bitboards
    uint64_t occupied[2] = {0, 0}; 
    uint64_t all_occ = 0;          

    // 3. Game State
    int side_to_move = WHITE;
    uint8_t castling_rights = 0; 
    int ep_square = -1;          
    uint64_t hash = 0;  
    uint64_t compute_hash();         

    // Utility methods
    void update_occupancy();
    void print_board();
    
    // NEW METHODS:
    void clear();
    void load_fen(const std::string& fen);

    void make_move(Move m);
    void undo_move();
};

// Global history stack to save board states
extern std::vector<Position> history;

// Zobrist Tables
extern uint64_t zobrist_pieces[2][6][64]; // [Color][Piece Type][Square]
extern uint64_t zobrist_side;             // Black to move
extern uint64_t zobrist_castling[16];     // 16 possible castling states
extern uint64_t zobrist_ep[8];            // 8 files for En Passant

void init_zobrist();

#endif