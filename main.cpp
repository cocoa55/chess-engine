#include <cstdint>
#include <iostream>

void print_board(uint64_t board) {
    for (int row{7}; row >= 0; row--) {
        for (int column{0}; column < 8; column++) {
            int square = row * 8 + column;
            std::cout << (is_set(board, square) ? "1 " : ". ");
        }
        std::cout << '\n';
    }
}
bool is_set(uint64_t board, int square) { return board & (uint64_t{1} << square); }

uint64_t set_bit(uint64_t board, int square) { return board | (uint64_t{1} << square); }

uint64_t clear_bit(uint64_t board, int square) { return board & ~(uint64_t{1} << square); }

uint64_t move_piece(uint64_t board, int from, int to) {
    board = clear_bit(board, from);
    return set_bit(board, to);
}

int main() {
    uint64_t pawns = 0xFF00;
    pawns = move_piece(pawns, 12, 28);
    print_board(pawns);
}
