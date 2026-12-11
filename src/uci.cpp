#include "uci.h"
#include "movegen.h"
#include <iostream>
#include <string>
#include <sstream>

// Helper function to clear the Transposition Table between games
void clear_tt() {
    for (int i = 0; i < TT_SIZE; i++) {
        tt[i] = {0, 0, 0, 0, {0, 0}};
    }
}

// Translates a string like "e2" into a square index (12)
int parse_square(std::string sq_str) {
    int file = sq_str[0] - 'a'; // 'a' becomes 0, 'h' becomes 7
    int rank = sq_str[1] - '1'; // '1' becomes 0, '8' becomes 7
    return rank * 8 + file;
}

std::string move_to_string(Move m) {
    if (m.from == m.to) return "0000";
    
    std::string s = "";
    s += char('a' + (m.from % 8));
    s += char('1' + (m.from / 8));
    s += char('a' + (m.to % 8));
    s += char('1' + (m.to / 8));
    
    // If it's a promotion move, append the piece character
    if (m.promo) {
        s += m.promo;
    }

    return s;
}

Move parse_move(Position& pos, std::string move_str) {
    std::vector<Move> moves = generate_legal_moves(pos);
    
    int from = parse_square(move_str.substr(0, 2));
    int to = parse_square(move_str.substr(2, 2));
    char promo_char = (move_str.length() == 5) ? move_str[4] : 0;

    for (Move m : moves) {
        // Match from square, to square, AND the promotion piece character
        if (m.from == from && m.to == to && m.promo == promo_char) {
            return m;
        }
    }
    
    return {0, 0}; 
}

void uci_loop() {
    // Ensure all output is flushed immediately so the GUI can read it
    std::cout << std::unitbuf;

    std::string line;
    Position pos;
    // Load the starting position by default
    pos.load_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");

    // Infinite loop listening for GUI commands
    while (std::getline(std::cin, line)) {
        std::istringstream iss(line);
        std::string command;
        iss >> command;

        if (command == "quit") {
            break; // Exit the engine
        } 
        else if (command == "uci") {
            // The Engine Handshake
            std::cout << "id name VChess" << "\n";
            std::cout << "id author Vansh" << "\n";
            std::cout << "uciok\n";
        } 
        else if (command == "isready") {
            // The GUI is checking if we are done initializing
            std::cout << "readyok\n";
        } 
        else if (command == "ucinewgame") {
            // Clear memory for a fresh game
            clear_tt();
            pos.load_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
        } 
        else if (command == "position") {
            std::string token;
            iss >> token;

            if (token == "startpos") {
                pos.load_fen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
                iss >> token; // Consume the word "moves" if it exists
            } 
            else if (token == "fen") {
                std::string fen = "";
                // A FEN string is always exactly 6 parts separated by spaces
                for (int i = 0; i < 6; i++) {
                    std::string fen_part;
                    iss >> fen_part;
                    fen += fen_part + " ";
                }
                pos.load_fen(fen);
                iss >> token; // Consume the word "moves" if it exists
            }

            // If a move list was provided, play through it to catch up to the current turn
            if (token == "moves") {
                std::string move_str;
                while (iss >> move_str) {
                    Move m = parse_move(pos, move_str);
                    if (m.from != m.to) { // If it's a valid move
                        pos.make_move(m);
                    }
                }
            }
        }
        else if (command == "go") {
            int time_ms = 1000; // Default to 1 second if no time is provided
            std::string token;
            
            // Parse the time controls
            while (iss >> token) {
                if (token == "movetime") {
                    iss >> time_ms;
                } else if (token == "wtime" && pos.side_to_move == WHITE) {
                    int wtime; 
                    iss >> wtime;
                    time_ms = wtime / 30; // Allocate 1/30th of remaining time
                } else if (token == "btime" && pos.side_to_move == BLACK) {
                    int btime; 
                    iss >> btime;
                    time_ms = btime / 30; 
                }
            }

            // Safety net: ensure we always search for at least 50 milliseconds
            if (time_ms < 50) time_ms = 50;

            // Start the brain!
            Move best = search_iterative(pos, time_ms);
            
            // Output the final decision for the GUI to read
            std::cout << "bestmove " << move_to_string(best) << std::endl;
        }
        else if (command == "stop") {
            //the stop flag (for future threading support)
            search_stopped = true;
        }
    }
}