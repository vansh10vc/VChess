#include "board.h"
#include <cctype>
#include <cstdlib>
#include <random>

uint64_t zobrist_pieces[2][6][64];
uint64_t zobrist_side;
uint64_t zobrist_castling[16];
uint64_t zobrist_ep[8];

void init_zobrist() {
    std::mt19937_64 rng(12345); 
    
    for (int c = 0; c < 2; c++) {
        for (int p = 0; p < 6; p++) {
            for (int s = 0; s < 64; s++) {
                zobrist_pieces[c][p][s] = rng();
            }
        }
    }
    zobrist_side = rng();
    for (int i = 0; i < 16; i++) zobrist_castling[i] = rng();
    for (int i = 0; i < 8; i++) zobrist_ep[i] = rng();
}

uint64_t Position::compute_hash() {
    uint64_t h = 0;
    uint64_t bb;

    for (int c = 0; c < 2; c++) {
        // 0=Pawn, 1=Knight, 2=Bishop, 3=Rook, 4=Queen, 5=King
        bb = pawns[c];   while(bb) { h ^= zobrist_pieces[c][0][pop_lsb(bb)]; }
        bb = knights[c]; while(bb) { h ^= zobrist_pieces[c][1][pop_lsb(bb)]; }
        bb = bishops[c]; while(bb) { h ^= zobrist_pieces[c][2][pop_lsb(bb)]; }
        bb = rooks[c];   while(bb) { h ^= zobrist_pieces[c][3][pop_lsb(bb)]; }
        bb = queens[c];  while(bb) { h ^= zobrist_pieces[c][4][pop_lsb(bb)]; }
        bb = kings[c];   while(bb) { h ^= zobrist_pieces[c][5][pop_lsb(bb)]; }
    }

    if (side_to_move == BLACK) h ^= zobrist_side;
    h ^= zobrist_castling[castling_rights];
    if (ep_square != -1) h ^= zobrist_ep[ep_square % 8];

    return h;
}

// Updates the aggregate occupancy bitboards
void Position::update_occupancy() {
    occupied[WHITE] = pawns[WHITE] | knights[WHITE] | bishops[WHITE] | rooks[WHITE] | queens[WHITE] | kings[WHITE];
    occupied[BLACK] = pawns[BLACK] | knights[BLACK] | bishops[BLACK] | rooks[BLACK] | queens[BLACK] | kings[BLACK];
    all_occ = occupied[WHITE] | occupied[BLACK];
}

// Prints the board to the terminal
void Position::print_board() {
    std::cout << "\n";
    for (int rank = 7; rank >= 0; rank--) { // Start from rank 8 down to 1
        std::cout << rank + 1 << "  ";
        for (int file = 0; file < 8; file++) {
            int sq = rank * 8 + file;
            char piece = '.';

            // Check White pieces
            if (test_bit(pawns[WHITE], sq)) piece = 'P';
            else if (test_bit(knights[WHITE], sq)) piece = 'N';
            else if (test_bit(bishops[WHITE], sq)) piece = 'B';
            else if (test_bit(rooks[WHITE], sq)) piece = 'R';
            else if (test_bit(queens[WHITE], sq)) piece = 'Q';
            else if (test_bit(kings[WHITE], sq)) piece = 'K';
            // Check Black pieces
            else if (test_bit(pawns[BLACK], sq)) piece = 'p';
            else if (test_bit(knights[BLACK], sq)) piece = 'n';
            else if (test_bit(bishops[BLACK], sq)) piece = 'b';
            else if (test_bit(rooks[BLACK], sq)) piece = 'r';
            else if (test_bit(queens[BLACK], sq)) piece = 'q';
            else if (test_bit(kings[BLACK], sq)) piece = 'k';

            std::cout << piece << " ";
        }
        std::cout << "\n";
    }
    std::cout << "\n   a b c d e f g h\n\n";
}

// Wipes the board completely clean
void Position::clear() {
    for (int i = 0; i < 2; i++) {
        pawns[i] = knights[i] = bishops[i] = rooks[i] = queens[i] = kings[i] = 0;
        occupied[i] = 0;
    }
    all_occ = 0;
    side_to_move = WHITE;
    castling_rights = 0;
    ep_square = -1;
}

// Parses a FEN string and sets up the board
void Position::load_fen(const std::string& fen) {
    clear(); // Start with an empty board

    int rank = 7; // Start at rank 8 (index 7)
    int file = 0; // Start at file 'a' (index 0)
    size_t i = 0; // String index (size_t to match fen.length())

    // 1. Parse Piece Placement
    for (; i < fen.length() && fen[i] != ' '; i++) {
        char c = fen[i];
        if (c == '/') {
            rank--;   // Drop down a rank
            file = 0; // Reset back to file 'a'
        } else if (isdigit(c)) {
            file += (c - '0'); // Skip empty squares
        } else {
            int sq = rank * 8 + file;
            
            // White pieces
            if (c == 'P') set_bit(pawns[WHITE], sq);
            else if (c == 'N') set_bit(knights[WHITE], sq);
            else if (c == 'B') set_bit(bishops[WHITE], sq);
            else if (c == 'R') set_bit(rooks[WHITE], sq);
            else if (c == 'Q') set_bit(queens[WHITE], sq);
            else if (c == 'K') set_bit(kings[WHITE], sq);
            // Black pieces
            else if (c == 'p') set_bit(pawns[BLACK], sq);
            else if (c == 'n') set_bit(knights[BLACK], sq);
            else if (c == 'b') set_bit(bishops[BLACK], sq);
            else if (c == 'r') set_bit(rooks[BLACK], sq);
            else if (c == 'q') set_bit(queens[BLACK], sq);
            else if (c == 'k') set_bit(kings[BLACK], sq);
            
            file++; // Move to the next square
        }
    }

    // 2. Parse Side to Move
    i++;
    side_to_move = (fen[i] == 'w') ? WHITE : BLACK;
    i++; // Skip the side char
    
    // 3. Parse Castling Rights
    i++;
    castling_rights = 0;
    while (i < fen.length() && fen[i] != ' ') {
        if (fen[i] == 'K') castling_rights |= 1; // Bit 0
        else if (fen[i] == 'Q') castling_rights |= 2; // Bit 1
        else if (fen[i] == 'k') castling_rights |= 4; // Bit 2
        else if (fen[i] == 'q') castling_rights |= 8; // Bit 3
        i++;
    }

    // 4. Parse En Passant Square
    i++;
    ep_square = -1;
    if (i < fen.length() && fen[i] != '-') {
        int ep_file = fen[i] - 'a';
        i++;
        int ep_rank = fen[i] - '1';
        ep_square = ep_rank * 8 + ep_file;
    }
    i++;

    // // 5. Parse Halfmove Clock
    // i++;
    // halfmove_clock = 0;
    // while (i < fen.length() && fen[i] != ' ') {
    //     halfmove_clock = halfmove_clock * 10 + (fen[i] - '0');
    //     i++;
    // }

    // // 6. Parse Fullmove Number
    // i++;
    // fullmove_number = 0;
    // while (i < fen.length() && fen[i] != ' ') {
    //     fullmove_number = fullmove_number * 10 + (fen[i] - '0');
    //     i++;
    // }
    // if (fullmove_number == 0) fullmove_number = 1;

    update_occupancy();
    hash = compute_hash();
}

// Define the global history stack
std::vector<Position> history;

void Position::make_move(Move m) {
    history.push_back(*this); // 1. Snapshot the state

    int us = side_to_move;
    int them = us ^ 1;
    
    // Save the EP square for this turn, then reset it for the next turn
    int current_ep = ep_square;
    ep_square = -1; 

    // 2. Handle Normal Captures
    if (test_bit(all_occ, m.to)) {
        clear_bit(pawns[them], m.to);
        clear_bit(knights[them], m.to);
        clear_bit(bishops[them], m.to);
        clear_bit(rooks[them], m.to);
        clear_bit(queens[them], m.to);
        clear_bit(kings[them], m.to);
    }

    // 3. Move our piece & Check for Pawn Specials
    if (test_bit(pawns[us], m.from)) { 
        clear_bit(pawns[us], m.from); 
        set_bit(pawns[us], m.to); 
        
        // Did we just double-push? Set the new EP square behind the pawn
        if (std::abs(m.to - m.from) == 16) {
            ep_square = (us == WHITE) ? m.from + 8 : m.from - 8;
        }
        
        // Did we just execute an En Passant capture? 
        // (We moved to the EP square, which means the victim is behind us)
        if (m.to == current_ep) {
            int victim_sq = (us == WHITE) ? m.to - 8 : m.to + 8;
            clear_bit(pawns[them], victim_sq);
        }

        // If pawn landed on Rank 8 (>=56) or Rank 1 (<=7)
        if (m.to >= 56 || m.to <= 7) {
            clear_bit(pawns[us], m.to); // Remove the pawn from the promotion square
            
            if (m.promo == 'n')      set_bit(knights[us], m.to);
            else if (m.promo == 'b') set_bit(bishops[us], m.to);
            else if (m.promo == 'r') set_bit(rooks[us], m.to);
            else                     set_bit(queens[us], m.to); // Default is Queen
        }
    }
    // (The rest of your pieces stay exactly the same)
    else if (test_bit(knights[us], m.from)) { clear_bit(knights[us], m.from); set_bit(knights[us], m.to); }
    else if (test_bit(bishops[us], m.from)) { clear_bit(bishops[us], m.from); set_bit(bishops[us], m.to); }
    else if (test_bit(rooks[us], m.from)) { clear_bit(rooks[us], m.from); set_bit(rooks[us], m.to); }
    else if (test_bit(queens[us], m.from)) { clear_bit(queens[us], m.from); set_bit(queens[us], m.to); }
    else if (test_bit(kings[us], m.from)) { 
        clear_bit(kings[us], m.from); set_bit(kings[us], m.to); 

        // 3a. CASTLING: Move the rook too!
        if (m.from == 4 && m.to == 6) {         // White Kingside
            clear_bit(rooks[WHITE], 7); set_bit(rooks[WHITE], 5);
        } else if (m.from == 4 && m.to == 2) {   // White Queenside
            clear_bit(rooks[WHITE], 0); set_bit(rooks[WHITE], 3);
        } else if (m.from == 60 && m.to == 62) { // Black Kingside
            clear_bit(rooks[BLACK], 63); set_bit(rooks[BLACK], 61);
        } else if (m.from == 60 && m.to == 58) { // Black Queenside
            clear_bit(rooks[BLACK], 56); set_bit(rooks[BLACK], 59);
        }
    }

    // 3b. UPDATE CASTLING RIGHTS
    // King moves => revoke both sides for that color
    if (m.from == 4)  castling_rights &= ~3;   // White king moved: clear bits 0,1
    if (m.from == 60) castling_rights &= ~12;  // Black king moved: clear bits 2,3
    // Rook moves from home => revoke that side
    if (m.from == 7  || m.to == 7)  castling_rights &= ~1;  // h1 rook (White Kingside)
    if (m.from == 0  || m.to == 0)  castling_rights &= ~2;  // a1 rook (White Queenside)
    if (m.from == 63 || m.to == 63) castling_rights &= ~4;  // h8 rook (Black Kingside)
    if (m.from == 56 || m.to == 56) castling_rights &= ~8;  // a8 rook (Black Queenside)

    // 4. Flip the turn and update blockers
    side_to_move ^= 1;
    update_occupancy();
    hash = compute_hash();
}

void Position::undo_move() {
    // Instantly restore the entire board state from the snapshot
    *this = history.back();
    history.pop_back();
}