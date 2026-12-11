#include "board.h"
#include "movegen.h"
#include "search.h"
#include "uci.h"

int main() {
    // 1. Boot up the engine systems
    init_movegen();
    init_zobrist();
    init_tt();
    
    // 2. Hand control over to the UCI protocol
    uci_loop();

    return 0;
}