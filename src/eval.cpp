#include "eval.h"
#include "movegen.h" // Needed for pop_lsb

// Centipawn values for pieces
const int PAWN_VAL   = 100;
const int KNIGHT_VAL = 320;
const int BISHOP_VAL = 330;
const int ROOK_VAL   = 500;
const int QUEEN_VAL  = 900;

const uint64_t FILE_MASKS[8] = {
    // A-file
    (1ULL << 0)  | (1ULL << 8)  | (1ULL << 16) | (1ULL << 24) |
    (1ULL << 32) | (1ULL << 40) | (1ULL << 48) | (1ULL << 56),

    // B-file
    (1ULL << 1)  | (1ULL << 9)  | (1ULL << 17) | (1ULL << 25) |
    (1ULL << 33) | (1ULL << 41) | (1ULL << 49) | (1ULL << 57),

    // C-file
    (1ULL << 2)  | (1ULL << 10) | (1ULL << 18) | (1ULL << 26) |
    (1ULL << 34) | (1ULL << 42) | (1ULL << 50) | (1ULL << 58),

    // D-file
    (1ULL << 3)  | (1ULL << 11) | (1ULL << 19) | (1ULL << 27) |
    (1ULL << 35) | (1ULL << 43) | (1ULL << 51) | (1ULL << 59),

    // E-file
    (1ULL << 4)  | (1ULL << 12) | (1ULL << 20) | (1ULL << 28) |
    (1ULL << 36) | (1ULL << 44) | (1ULL << 52) | (1ULL << 60),

    // F-file
    (1ULL << 5)  | (1ULL << 13) | (1ULL << 21) | (1ULL << 29) |
    (1ULL << 37) | (1ULL << 45) | (1ULL << 53) | (1ULL << 61),

    // G-file
    (1ULL << 6)  | (1ULL << 14) | (1ULL << 22) | (1ULL << 30) |
    (1ULL << 38) | (1ULL << 46) | (1ULL << 54) | (1ULL << 62),

    // H-file
    (1ULL << 7)  | (1ULL << 15) | (1ULL << 23) | (1ULL << 31) |
    (1ULL << 39) | (1ULL << 47) | (1ULL << 55) | (1ULL << 63)
};

// Piece-Square Tables (White's Perspective)
// Black pieces should use the vertically mirrored index.

const int pawn_pst[64] = {
    0,   0,   0,   0,   0,   0,   0,   0,
    5,  10,  10, -20, -20,  10,  10,   5,
    5,  -5, -10,   0,   0, -10,  -5,   5,
    0,   0,   0,  20,  20,   0,   0,   0,
    5,   5,  10,  25,  25,  10,   5,   5,
    10,  10,  20,  30,  30,  20,  10,  10,
    50,  50,  50,  50,  50,  50,  50,  50,
    0,   0,   0,   0,   0,   0,   0,   0
};

const int knight_pst[64] = {
    -50, -40, -30, -30, -30, -30, -40, -50,
    -40, -20,   0,   5,   5,   0, -20, -40,
    -30,   5,  10,  15,  15,  10,   5, -30,
    -30,   0,  15,  20,  20,  15,   0, -30,
    -30,   5,  15,  20,  20,  15,   5, -30,
    -30,   0,  10,  15,  15,  10,   0, -30,
    -40, -20,   0,   0,   0,   0, -20, -40,
    -50, -40, -30, -30, -30, -30, -40, -50
};

const int bishop_pst[64] = {
    -20, -10, -10, -10, -10, -10, -10, -20,
    -10,   5,   0,   0,   0,   0,   5, -10,
    -10,  10,  10,  10,  10,  10,  10, -10,
    -10,   0,  10,  10,  10,  10,   0, -10,
    -10,   5,   5,  10,  10,   5,   5, -10,
    -10,   0,   5,  10,  10,   5,   0, -10,
    -10,   0,   0,   0,   0,   0,   0, -10,
    -20, -10, -10, -10, -10, -10, -10, -20
};

const int rook_pst[64] = {
    0,   0,   0,   5,   5,   0,   0,   0,
    -5,   0,   0,   0,   0,   0,   0,  -5,
    -5,   0,   0,   0,   0,   0,   0,  -5,
    -5,   0,   0,   0,   0,   0,   0,  -5,
    -5,   0,   0,   0,   0,   0,   0,  -5,
    -5,   0,   0,   0,   0,   0,   0,  -5,
    5,  10,  10,  10,  10,  10,  10,   5,
    0,   0,   0,   0,   0,   0,   0,   0
};

const int queen_pst[64] = {
    -20, -10, -10,  -5,  -5, -10, -10, -20,
    -10,   0,   5,   0,   0,   0,   0, -10,
    -10,   5,   5,   5,   5,   5,   0, -10,
    0,   0,   5,   5,   5,   5,   0,  -5,
    -5,   0,   5,   5,   5,   5,   0,  -5,
    -10,   0,   5,   5,   5,   5,   0, -10,
    -10,   0,   0,   0,   0,   0,   0, -10,
    -20, -10, -10,  -5,  -5, -10, -10, -20
};

// Middlegame King PST
const int king_pst[64] = {
    20,  30,  10,   0,   0,  10,  30,  20,
    20,  20,   0,   0,   0,   0,  20,  20,
    -10, -20, -20, -20, -20, -20, -20, -10,
    -20, -30, -30, -40, -40, -30, -30, -20,
    -30, -40, -40, -50, -50, -40, -40, -30,
    -30, -40, -40, -50, -50, -40, -40, -30,
    -30, -40, -40, -50, -50, -40, -40, -30,
    -30, -40, -40, -50, -50, -40, -40, -30
};

int king_safety(Position& pos, int color) {
    int score = 0;
    uint64_t king_bb = pos.kings[color];
    
    // If the king is missing (shouldn't happen in a real game), just return 0
    if (!king_bb) return 0; 
    
    int sq = pop_lsb(king_bb);
    int file = sq % 8; // 0 = A-file, 7 = H-file

    uint64_t file_mask = FILE_MASKS[file];
    int them = color ^ 1;

    // 1. OPEN FILE PENALTY
    // Are there any friendly pawns on the King's file?
    if ((pos.pawns[color] & file_mask) == 0) {
        score -= 30; // Semi-open file penalty
        
        // Are there any enemy pawns on the King's file?
        if ((pos.pawns[them] & file_mask) == 0) {
            score -= 20; // Fully open file penalty (Total: -50)
        }
    }

    // 2. PAWN SHIELD BONUS
    // Create a mask of the King's file AND the adjacent files
    uint64_t shield_mask = file_mask;
    if (file > 0) shield_mask |= FILE_MASKS[file - 1]; // File to the left
    if (file < 7) shield_mask |= FILE_MASKS[file + 1]; // File to the right

    // Count how many friendly pawns are inside the shield zone
    int shield_pawns = __builtin_popcountll(pos.pawns[color] & shield_mask);
    score += shield_pawns * 10; // +10 centipawns per protecting pawn

    return score;
}

// ==========================================
// THE EVALUATION FUNCTION
// ==========================================

int evaluate(Position& pos) {
    int white_score = 0;
    int black_score = 0;
    uint64_t bb;
    int sq;

    // --- WHITE EVALUATION (Standard Lookup) ---
    bb = pos.pawns[WHITE];   while(bb) { sq = pop_lsb(bb); white_score += PAWN_VAL   + pawn_pst[sq]; }
    bb = pos.knights[WHITE]; while(bb) { sq = pop_lsb(bb); white_score += KNIGHT_VAL + knight_pst[sq]; }
    bb = pos.bishops[WHITE]; while(bb) { sq = pop_lsb(bb); white_score += BISHOP_VAL + bishop_pst[sq]; }
    bb = pos.rooks[WHITE];   while(bb) { sq = pop_lsb(bb); white_score += ROOK_VAL   + rook_pst[sq]; }
    bb = pos.queens[WHITE];  while(bb) { sq = pop_lsb(bb); white_score += QUEEN_VAL  + queen_pst[sq]; }
    bb = pos.kings[WHITE];   while(bb) { sq = pop_lsb(bb); white_score += king_pst[sq]; } // King has no base value to sum!

    // --- BLACK EVALUATION (Mirrored with ^ 56) ---
    bb = pos.pawns[BLACK];   while(bb) { sq = pop_lsb(bb); black_score += PAWN_VAL   + pawn_pst[sq ^ 56]; }
    bb = pos.knights[BLACK]; while(bb) { sq = pop_lsb(bb); black_score += KNIGHT_VAL + knight_pst[sq ^ 56]; }
    bb = pos.bishops[BLACK]; while(bb) { sq = pop_lsb(bb); black_score += BISHOP_VAL + bishop_pst[sq ^ 56]; }
    bb = pos.rooks[BLACK];   while(bb) { sq = pop_lsb(bb); black_score += ROOK_VAL   + rook_pst[sq ^ 56]; }
    bb = pos.queens[BLACK];  while(bb) { sq = pop_lsb(bb); black_score += QUEEN_VAL  + queen_pst[sq ^ 56]; }
    bb = pos.kings[BLACK];   while(bb) { sq = pop_lsb(bb); black_score += king_pst[sq ^ 56]; }

    white_score += king_safety(pos, WHITE);
    black_score += king_safety(pos, BLACK);

    // Absolute Score
    int score = white_score - black_score;

    // Negamax Format
    return (pos.side_to_move == WHITE) ? score : -score;
}