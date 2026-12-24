#pragma once

#include <cstdint>
#include <iostream>

#include "inplacevector.hpp"

inline bool is_set(const uint64_t board, int square) { return board & (uint64_t{1} << square); }

inline uint64_t set_bit(const uint64_t board, const int square) { return board | (uint64_t{1} << square); }

inline uint64_t clear_bit(const uint64_t board, int square) { return board & ~(uint64_t{1} << square); }

inline uint64_t move_piece(uint64_t board, int from, int to) {
    board = clear_bit(board, from);
    return set_bit(board, to);
}

inline void print_board(const uint64_t board) {
    for (int row{7}; row >= 0; row--) {
        for (int column = 0; column < 8; column++) {
            const int square = row * 8 + column;
            std::cout << (is_set(board, square) ? "1 " : ". ");
        }
        std::cout << '\n';
    }
}

struct Board {
    uint64_t white_pawns = 0;
    uint64_t white_rooks = 0;
    uint64_t white_knights = 0;
    uint64_t white_bishops = 0;
    uint64_t white_queen = 0;
    uint64_t white_king = 0;

    uint64_t black_pawns = 0;
    uint64_t black_rooks = 0;
    uint64_t black_knights = 0;
    uint64_t black_bishops = 0;
    uint64_t black_queen = 0;
    uint64_t black_king = 0;

    bool white_to_move = true;
    uint64_t en_passant = 0; // the square a pawn just jumped over, 0 if none
    uint64_t unmoved = 0;    // kings and rooks that haven't moved yet, for castling
};

struct Move {
    int from;
    int to;
    char promotion = 0; // 'q', 'r', 'b' or 'n', 0 if none
};

using MoveList = InplaceVector<Move, 256>;

inline Board starting_board() {
    Board b;

    b.white_pawns = 0xFF00;

    b.white_rooks = set_bit(b.white_rooks, 0);
    b.white_rooks = set_bit(b.white_rooks, 7);

    b.white_knights = set_bit(b.white_knights, 1);
    b.white_knights = set_bit(b.white_knights, 6);

    b.white_bishops = set_bit(b.white_bishops, 2);
    b.white_bishops = set_bit(b.white_bishops, 5);

    b.white_queen = set_bit(b.white_queen, 3);
    b.white_king = set_bit(b.white_king, 4);

    b.black_pawns = b.white_pawns << 40;
    b.black_rooks = b.white_rooks << 56;
    b.black_knights = b.white_knights << 56;
    b.black_bishops = b.white_bishops << 56;
    b.black_queen = b.white_queen << 56;
    b.black_king = b.white_king << 56;

    b.unmoved = b.white_king | b.white_rooks | b.black_king | b.black_rooks;

    return b;
}
