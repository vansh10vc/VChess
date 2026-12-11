#include "movegen.h"
#include "board.h"
#include <cstdint>
#include <iostream>

// Define the actual tables in memory
uint64_t knight_attacks[64];
uint64_t king_attacks[64];
uint64_t pawn_attacks[2][64];

void init_movegen() {
    for (int sq = 0; sq < 64; sq++) {
        knight_attacks[sq] = 0;
        king_attacks[sq] = 0;
        
        int rank = sq / 8;
        int file = sq % 8;

        // 1. Calculate Knight Jumps
        // A knight moves in an L-shape: +/- 2 rank and +/- 1 file, or vice versa
        int n_offsets[8][2] = {{2,1}, {1,2}, {-1,2}, {-2,1}, {-2,-1}, {-1,-2}, {1,-2}, {2,-1}};
        for (int i = 0; i < 8; i++) {
            int r = rank + n_offsets[i][0];
            int f = file + n_offsets[i][1];
            
            // If the target square is on the board, flip the bit!
            if (r >= 0 && r <= 7 && f >= 0 && f <= 7) {
                knight_attacks[sq] |= (1ULL << (r * 8 + f));
            }
        }

        // 2. Calculate King Moves
        // A king moves exactly 1 square in any of the 8 directions
        int k_offsets[8][2] = {{1,0}, {1,1}, {0,1}, {-1,1}, {-1,0}, {-1,-1}, {0,-1}, {1,-1}};
        for (int i = 0; i < 8; i++) {
            int r = rank + k_offsets[i][0];
            int f = file + k_offsets[i][1];
            
            if (r >= 0 && r <= 7 && f >= 0 && f <= 7) {
                king_attacks[sq] |= (1ULL << (r * 8 + f));
            }
        }

        // 3. Calculate Pawn Attacks (Captures only!)
        for (int sq = 0; sq < 64; sq++) {
            pawn_attacks[WHITE][sq] = 0;
            pawn_attacks[BLACK][sq] = 0;

            int rank = sq / 8;
            int file = sq % 8;

            // WHITE PAWNS (Move North)
            if (rank < 7) { // Cannot attack if on the 8th rank
                // Attack North-West (+7)
                if (file > 0) pawn_attacks[WHITE][sq] |= (1ULL << (sq + 7));
                // Attack North-East (+9)
                if (file < 7) pawn_attacks[WHITE][sq] |= (1ULL << (sq + 9));
            }

            // BLACK PAWNS (Move South)
            if (rank > 0) { // Cannot attack if on the 1st rank
                // Attack South-West (-9)
                if (file > 0) pawn_attacks[BLACK][sq] |= (1ULL << (sq - 9));
                // Attack South-East (-7)
                if (file < 7) pawn_attacks[BLACK][sq] |= (1ULL << (sq - 7));
            }
        }
    }
}

// A lifesaver function for debugging attack maps
void print_bitboard(uint64_t bb) {
    std::cout << "\n";
    for (int rank = 7; rank >= 0; rank--) {
        std::cout << rank + 1 << "  ";
        for (int file = 0; file < 8; file++) {
            int sq = rank * 8 + file;
            if (bb & (1ULL << sq)) {
                std::cout << "1 "; // Bit is set!
            } else {
                std::cout << ". "; // Empty
            }
        }
        std::cout << "\n";
    }
    std::cout << "\n   a b c d e f g h\n\n";
}

// --- ROOK ATTACKS (North, South, East, West) ---
uint64_t get_rook_attacks(int sq, uint64_t occupancy) {
    uint64_t attacks = 0;
    int s;

    // North (+8)
    s = sq;
    while ((s += 8) < 64) {
        attacks |= (1ULL << s);
        if (occupancy & (1ULL << s)) break; // Hit a piece, stop sliding
    }
    // South (-8)
    s = sq;
    while ((s -= 8) >= 0) {
        attacks |= (1ULL << s);
        if (occupancy & (1ULL << s)) break;
    }
    // East (+1, but stop if we hit the 'h' file)
    s = sq;
    while (s % 8 != 7) {
        s += 1;
        attacks |= (1ULL << s);
        if (occupancy & (1ULL << s)) break;
    }
    // West (-1, but stop if we hit the 'a' file)
    s = sq;
    while (s % 8 != 0) {
        s -= 1;
        attacks |= (1ULL << s);
        if (occupancy & (1ULL << s)) break;
    }

    return attacks;
}

// --- BISHOP ATTACKS (NE, NW, SE, SW) ---
uint64_t get_bishop_attacks(int sq, uint64_t occupancy) {
    uint64_t attacks = 0;
    int s;

    // North-East (+9)
    s = sq;
    while (s < 56 && s % 8 != 7) { // Don't wrap off top or right edge
        s += 9;
        attacks |= (1ULL << s);
        if (occupancy & (1ULL << s)) break;
    }
    // North-West (+7)
    s = sq;
    while (s < 56 && s % 8 != 0) {
        s += 7;
        attacks |= (1ULL << s);
        if (occupancy & (1ULL << s)) break;
    }
    // South-East (-7)
    s = sq;
    while (s >= 8 && s % 8 != 7) {
        s -= 7;
        attacks |= (1ULL << s);
        if (occupancy & (1ULL << s)) break;
    }
    // South-West (-9)
    s = sq;
    while (s >= 8 && s % 8 != 0) {
        s -= 9;
        attacks |= (1ULL << s);
        if (occupancy & (1ULL << s)) break;
    }

    return attacks;
}

// --- QUEEN ATTACKS ---
uint64_t get_queen_attacks(int sq, uint64_t occupancy) {
    return get_rook_attacks(sq, occupancy) | get_bishop_attacks(sq, occupancy);
}

std::vector<Move> generate_pseudo_moves(Position& pos) {
    std::vector<Move> moves;
    
    // Make sure we have the latest occupancy data
    pos.update_occupancy(); 

    // ==========================================
    // 1. WHITE PAWN PUSHES
    // ==========================================
    if (pos.side_to_move == WHITE) {
        
        // Single Pushes: Shift all white pawns North (+8), AND with empty squares (~all_occ)
        uint64_t single_pushes = (pos.pawns[WHITE] << 8) & ~pos.all_occ;
        
        // Save the single pushes so we can use them to calculate double pushes
        uint64_t push_targets = single_pushes; 

        // Double Pushes: Shift the successful single pushes North again (+8)
        // But ONLY keep the ones that land on Rank 4 (which is squares 24 to 31)
        uint64_t double_pushes = (single_pushes << 8) & ~pos.all_occ & RANK_4;

        while (push_targets) {
            int to_sq = pop_lsb(push_targets);
            int from_sq = to_sq - 8; 
            
            // If landing on Rank 8, generate all 4 possible promotion options
            if (to_sq >= 56) {
                moves.push_back({from_sq, to_sq, 'q'});
                moves.push_back({from_sq, to_sq, 'r'});
                moves.push_back({from_sq, to_sq, 'b'});
                moves.push_back({from_sq, to_sq, 'n'});
            } else {
                moves.push_back({from_sq, to_sq, 0}); // Normal push
            }
        }

        // --- EXTRACT DOUBLE PUSHES ---
        while (double_pushes) {
            int to_sq = pop_lsb(double_pushes);
            int from_sq = to_sq - 16; // Came from 2 ranks back (-16)
            moves.push_back({from_sq, to_sq});
        }
    } else { 
        // ==========================================
        // BLACK PAWN PUSHES
        // ==========================================
        // Single Pushes: Shift Black pawns South (-8)
        uint64_t single_pushes = (pos.pawns[BLACK] >> 8) & ~pos.all_occ;
        uint64_t push_targets = single_pushes; 

        // Double Pushes: Shift South again, mask against Rank 5
        uint64_t double_pushes = (single_pushes >> 8) & ~pos.all_occ & RANK_5;

        // Extract Single Pushes
        // Extract Single Pushes
        while (push_targets) {
            int to_sq = pop_lsb(push_targets);
            int from_sq = to_sq + 8; 
            
            // If landing on Rank 1, generate all 4 promotion options
            if (to_sq <= 7) {
                moves.push_back({from_sq, to_sq, 'q'});
                moves.push_back({from_sq, to_sq, 'r'});
                moves.push_back({from_sq, to_sq, 'b'});
                moves.push_back({from_sq, to_sq, 'n'});
            } else {
                moves.push_back({from_sq, to_sq, 0}); // Normal push
            }
        }

        // Extract Double Pushes
        while (double_pushes) {
            int to_sq = pop_lsb(double_pushes);
            int from_sq = to_sq + 16; // Came from +16 North
            moves.push_back({from_sq, to_sq});
        }
    }

    int us = pos.side_to_move; // 0 for White, 1 for Black
    int them = us ^ 1; // The enemy color
    // ==========================================
    // 1.5 EN PASSANT (Both Colors)
    // ==========================================
    if (pos.ep_square != -1) {
        // Reverse attack: If an enemy pawn was on the EP square, would it attack our pawns?
        uint64_t ep_attackers = pawn_attacks[them][pos.ep_square] & pos.pawns[us];
        
        while (ep_attackers) {
            int from_sq = pop_lsb(ep_attackers);
            moves.push_back({from_sq, pos.ep_square});
        }
    }


    // ==========================================
    // 2. KNIGHT MOVES
    // ==========================================
    uint64_t knights = pos.knights[us];
    
    // Loop through however many knights we have on the board
    while (knights) {
        int from_sq = pop_lsb(knights); // Instantly find the knight
        
        // Grab attacks from our encyclopedia, mask out friendly pieces!
        uint64_t attacks = knight_attacks[from_sq] & ~pos.occupied[us];
        
        // Extract all valid target squares
        while (attacks) {
            int to_sq = pop_lsb(attacks);
            moves.push_back({from_sq, to_sq});
        }
    }

    // ==========================================
    // 3. KING MOVES
    // ==========================================
    uint64_t kings = pos.kings[us];
    
    while (kings) {
        int from_sq = pop_lsb(kings);
        
        // Grab attacks from encyclopedia, mask out friendly pieces
        uint64_t attacks = king_attacks[from_sq] & ~pos.occupied[us];
        
        while (attacks) {
            int to_sq = pop_lsb(attacks);
            moves.push_back({from_sq, to_sq});
        }
    }


    // ==========================================
    // 4. PAWN CAPTURES
    // ==========================================
    uint64_t pawns = pos.pawns[us];
    while (pawns) {
        int from_sq = pop_lsb(pawns);
        uint64_t attacks = pawn_attacks[us][from_sq] & pos.occupied[them];
        
        while (attacks) {
            int to_sq = pop_lsb(attacks);
            
            // Captures landing on Rank 8 or Rank 1 are promotion captures
            if (to_sq >= 56 || to_sq <= 7) {
                moves.push_back({from_sq, to_sq, 'q'});
                moves.push_back({from_sq, to_sq, 'r'});
                moves.push_back({from_sq, to_sq, 'b'});
                moves.push_back({from_sq, to_sq, 'n'});
            } else {
                moves.push_back({from_sq, to_sq, 0}); // Normal capture
            }
        }
    }

    // ==========================================
    // 5. SLIDING PIECES (Bishops, Rooks, Queens)
    // ==========================================
    // Note: Sliding pieces need the 'all_occ' board to know where to stop sliding!

    // BISHOPS
    uint64_t bishops = pos.bishops[us];
    while (bishops) {
        int from_sq = pop_lsb(bishops);
        // Ask the Ray Caster, then mask out our own pieces
        uint64_t attacks = get_bishop_attacks(from_sq, pos.all_occ) & ~pos.occupied[us];
        while (attacks) {
            int to_sq = pop_lsb(attacks);
            moves.push_back({from_sq, to_sq});
        }
    }

    // ROOKS
    uint64_t rooks = pos.rooks[us];
    while (rooks) {
        int from_sq = pop_lsb(rooks);
        uint64_t attacks = get_rook_attacks(from_sq, pos.all_occ) & ~pos.occupied[us];
        while (attacks) {
            int to_sq = pop_lsb(attacks);
            moves.push_back({from_sq, to_sq});
        }
    }

    // QUEENS
    uint64_t queens = pos.queens[us];
    while (queens) {
        int from_sq = pop_lsb(queens);
        uint64_t attacks = get_queen_attacks(from_sq, pos.all_occ) & ~pos.occupied[us];
        while (attacks) {
            int to_sq = pop_lsb(attacks);
            moves.push_back({from_sq, to_sq});
        }
    }

    // ==========================================
    // 6. CASTLING (with full legality checks)
    // ==========================================
    // Can't castle while in check
    if (!is_square_attacked(pos, __builtin_ctzll(pos.kings[us]), them)) {
        if (us == WHITE) {
            // Kingside (O-O): f1 and g1 must be empty, and f1 must not be attacked
            if (pos.castling_rights & 1) {
                if (!test_bit(pos.all_occ, 5) && !test_bit(pos.all_occ, 6)
                    && !is_square_attacked(pos, 5, BLACK)) {
                    moves.push_back({4, 6}); // e1 King to g1
                }
            }
            // Queenside (O-O-O): b1, c1, d1 must be empty, and d1 must not be attacked
            if (pos.castling_rights & 2) {
                if (!test_bit(pos.all_occ, 1) && !test_bit(pos.all_occ, 2) && !test_bit(pos.all_occ, 3)
                    && !is_square_attacked(pos, 3, BLACK)) {
                    moves.push_back({4, 2}); // e1 King to c1
                }
            }
        } else { // BLACK
            // Kingside (O-O): f8 and g8 must be empty, and f8 must not be attacked
            if (pos.castling_rights & 4) {
                if (!test_bit(pos.all_occ, 61) && !test_bit(pos.all_occ, 62)
                    && !is_square_attacked(pos, 61, WHITE)) {
                    moves.push_back({60, 62}); // e8 King to g8
                }
            }
            // Queenside (O-O-O): b8, c8, d8 must be empty, and d8 must not be attacked
            if (pos.castling_rights & 8) {
                if (!test_bit(pos.all_occ, 57) && !test_bit(pos.all_occ, 58) && !test_bit(pos.all_occ, 59)
                    && !is_square_attacked(pos, 59, WHITE)) {
                    moves.push_back({60, 58}); // e8 King to c8
                }
            }
        }
    }

    return moves;
}

bool is_square_attacked(Position& pos, int sq, int attacker_color) {
    int defender_color = attacker_color ^ 1;

    // 1. Attacked by Pawns? (Use the defender's pawn attacks to look backwards)
    if (pawn_attacks[defender_color][sq] & pos.pawns[attacker_color]) return true;
    
    // 2. Attacked by Knights?
    if (knight_attacks[sq] & pos.knights[attacker_color]) return true;
    
    // 3. Attacked by Kings?
    if (king_attacks[sq] & pos.kings[attacker_color]) return true;
    
    // 4. Attacked by Bishops or Queens? (Diagonals)
    uint64_t diagonal_attackers = pos.bishops[attacker_color] | pos.queens[attacker_color];
    if (get_bishop_attacks(sq, pos.all_occ) & diagonal_attackers) return true;
    
    // 5. Attacked by Rooks or Queens? (Straight lines)
    uint64_t straight_attackers = pos.rooks[attacker_color] | pos.queens[attacker_color];
    if (get_rook_attacks(sq, pos.all_occ) & straight_attackers) return true;

    return false; // Square is completely safe!
}

// Returns true if the specified color's King is currently being attacked
bool is_in_check(Position& pos, int color) {
    // Find the King's exact square using hardware trailing-zero count
    int king_sq = __builtin_ctzll(pos.kings[color]); 
    int enemy_color = color ^ 1;
    
    return is_square_attacked(pos, king_sq, enemy_color);
}

// The Final Master Function: Generates strictly 100% legal chess moves
std::vector<Move> generate_legal_moves(Position& pos) {
    // 1. Get all the physics-based moves
    std::vector<Move> pseudo_moves = generate_pseudo_moves(pos);
    std::vector<Move> legal_moves;
    
    int us = pos.side_to_move;

    // 2. The Legality Filter (Make/Unmake)
    for (Move m : pseudo_moves) {
        pos.make_move(m); // Physically play the move
        
        // After make_move, it is the enemy's turn. 
        // We must check if 'us' (the person who just moved) walked into check.
        if (!is_in_check(pos, us)) {
            // The move is safe! Add it to the official list.
            legal_moves.push_back(m); 
        }
        
        pos.undo_move(); // Instantly restore the board
    }

    return legal_moves;
}

std::vector<Move> generate_legal_captures(Position& pos) {
    std::vector<Move> legal_moves = generate_legal_moves(pos);
    std::vector<Move> captures;
    
    int us = pos.side_to_move;
    int them = us ^ 1;

    for (Move m : legal_moves) {
        // A move is a capture if it lands on an occupied enemy square,
        // OR if it is an En Passant capture: a PAWN moving diagonally onto the ep_square.
        // (ep_square is an empty square, so any other piece moving there is a quiet move.)
        bool normal_capture = test_bit(pos.occupied[them], m.to);
        bool en_passant = m.to == pos.ep_square
                          && test_bit(pos.pawns[us], m.from)
                          && (m.from % 8) != (m.to % 8);
        if (normal_capture || en_passant) {
            captures.push_back(m);
        }
    }
    
    return captures;
}

// Returns the total number of valid leaf nodes at a specific depth
uint64_t perft(Position& pos, int depth) {
    if (depth == 0) return 1; // Reached the end of a branch
    
    uint64_t nodes = 0;
    std::vector<Move> moves = generate_legal_moves(pos);
    
    for (Move m : moves) {
        pos.make_move(m);
        nodes += perft(pos, depth - 1); // Go one level deeper
        pos.undo_move();
    }
    
    return nodes;
}