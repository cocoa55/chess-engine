#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>

#include "board.hpp"
#include "moves.hpp"

constexpr Score open_column = {50, -15};    // rook with no pawns in its column
constexpr Score half_open_column = {0, 25}; // rook with only enemy pawns in its column
constexpr Score king_shield = {16, -7};     // for each pawn just in front of the king
constexpr Score bishop_freedom = {5, 3};    // for each square it can safely go to
constexpr Score rook_freedom = {5, 1};

// by row: how far the pawn has come
constexpr std::array<Score, 8> passed_pawn = {
    Score{0, 0}, Score{-5, 15}, Score{-40, 45}, Score{-35, 75}, Score{0, 85}, Score{15, 115}, Score{30, 75}, Score{0, 0},
};

struct Side {
    uint64_t pawns, knights, bishops, rooks, queens, king;

    constexpr uint64_t all() const { return pawns | knights | bishops | rooks | queens | king; }
};

// turn the board upside down, so Black can be scored as if it were White
constexpr Side flip(const Side &s) {
    return {__builtin_bswap64(s.pawns), __builtin_bswap64(s.knights), __builtin_bswap64(s.bishops),
            __builtin_bswap64(s.rooks), __builtin_bswap64(s.queens),  __builtin_bswap64(s.king)};
}

constexpr uint64_t fill_up(uint64_t squares) {
    squares |= squares << 8;
    squares |= squares << 16;
    return squares | squares << 32;
}

constexpr uint64_t fill_down(uint64_t squares) {
    squares |= squares >> 8;
    squares |= squares >> 16;
    return squares | squares >> 32;
}

// the squares directly left and right of these
constexpr uint64_t beside(const uint64_t squares) {
    constexpr uint64_t a = 0x0101010101010101;
    constexpr uint64_t h = a << 7;
    return (squares & ~h) << 1 | (squares & ~a) >> 1;
}

template <typename Function> constexpr void for_each_square(uint64_t squares, const Function function) {
    while (squares != 0) {
        function(std::countr_zero(squares));
        squares &= squares - 1; // clears the lowest 1
    }
}

// what depends on more than one piece, for `own`, which moves up the board
inline Score side_score(const Side &own, const Side &enemy) {
    Score score;
    const uint64_t all_pieces = own.all() | enemy.all();
    const uint64_t guarded = black_pawn_captures(enemy.pawns, ~uint64_t{0});
    const uint64_t safe = ~own.all() & ~guarded;
    for_each_square(own.bishops, [&](const int s) {
        score.add(bishop_freedom, std::popcount(bishop_moves(s, all_pieces) & safe));
    });
    for_each_square(own.rooks, [&](const int s) {
        score.add(rook_freedom, std::popcount(rook_moves(s, all_pieces) & safe));
    });

    // a passed pawn has no enemy pawn ahead, in its own column or the ones beside it
    const uint64_t stoppable = fill_down(enemy.pawns) >> 8;
    const uint64_t passed = own.pawns & ~stoppable & ~beside(stoppable);
    for_each_square(passed, [&](const int s) { score.add(passed_pawn[s / 8]); });

    const uint64_t own_columns = fill_up(fill_down(own.pawns));
    const uint64_t enemy_columns = fill_up(fill_down(enemy.pawns));
    score.add(open_column, std::popcount(own.rooks & ~own_columns & ~enemy_columns));
    score.add(half_open_column, std::popcount(own.rooks & ~own_columns & enemy_columns));

    const uint64_t front = (own.king | beside(own.king)) << 8;
    score.add(king_shield, std::popcount(own.pawns & (front | front << 8)));
    return score;
}

// above 0 = White is ahead
inline int evaluate(const Board &b) {
    const Side white{b.white_pawns, b.white_knights, b.white_bishops, b.white_rooks, b.white_queen, b.white_king};
    const Side black{b.black_pawns, b.black_knights, b.black_bishops, b.black_rooks, b.black_queen, b.black_king};

    Score score = b.score; // material and squares, kept up to date by make_move
    score.add(side_score(white, black));
    score.add(side_score(flip(black), flip(white)), -1);

    const int pieces_left = std::min(24, b.pieces_left); // promotions can go past 24
    return (score.midgame * pieces_left + score.endgame * (24 - pieces_left)) / 24;
}
