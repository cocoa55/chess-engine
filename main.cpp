#include <cstdint>
#include <iostream>

bool is_set(uint64_t board, int square) { return board & (uint64_t{1} << square); }

uint64_t set_bit(uint64_t board, int square) { return board | (uint64_t{1} << square); }

uint64_t clear_bit(uint64_t board, int square) { return board & ~(uint64_t{1} << square); }

uint64_t move_piece(uint64_t board, int from, int to) {
    board = clear_bit(board, from);
    return set_bit(board, to);
}

void print_board(uint64_t board) {
    for (int row{7}; row >= 0; row--) {
        for (int column{0}; column < 8; column++) {
            int square = row * 8 + column;
            std::cout << (is_set(board, square) ? "1 " : ". ");
        }
        std::cout << '\n';
    }
}

int main() {
    uint64_t white_pawns = 0xFF00;

    uint64_t white_rooks = 0;
    white_rooks = set_bit(white_rooks, 0);
    white_rooks = set_bit(white_rooks, 7);

    uint64_t white_knights = 0;
    white_knights = set_bit(white_knights, 1);
    white_knights = set_bit(white_knights, 6);

    uint64_t white_bishops = 0;
    white_bishops = set_bit(white_bishops, 2);
    white_bishops = set_bit(white_bishops, 5);

    uint64_t white_king = 0;
    white_king = set_bit(white_king, 4);

    uint64_t white_queen = 0;
    white_queen = set_bit(white_queen, 3);

    uint64_t black_pawns = white_pawns << 40;
    uint64_t black_rooks = white_rooks << 56;
    uint64_t black_knights = white_knights << 56;
    uint64_t black_bishops = white_bishops << 56;
    uint64_t black_king = white_king << 56;
    uint64_t black_queen = white_queen << 56;

    uint64_t white_pieces = white_pawns | white_rooks | white_knights
    | white_bishops | white_queen | white_king;

    uint64_t black_pieces = black_pawns | black_rooks | black_knights
    | black_bishops | black_queen | black_king;

    uint64_t all_pieces = white_pieces | black_pieces;

    print_board(all_pieces);
}
