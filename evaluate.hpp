#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>

#include "board.hpp"
#include "moves.hpp"

// In hundredths of a pawn. evaluate() blends the two as pieces come off the board.
struct Score {
    int midgame = 0;
    int endgame = 0;

    constexpr void add(const Score s, const int times = 1) {
        midgame += s.midgame * times;
        endgame += s.endgame * times;
    }
};

constexpr Score pawn_value = {105, 110};
constexpr Score knight_value = {375, 220};
constexpr Score bishop_value = {370, 225};
constexpr Score rook_value = {500, 385};
constexpr Score queen_value = {1035, 800};

constexpr Score open_column = {50, -15};    // rook with no pawns in its column
constexpr Score half_open_column = {0, 25}; // rook with only enemy pawns in its column
constexpr Score king_shield = {16, -7};     // for each pawn just in front of the king
constexpr Score bishop_freedom = {5, 3};    // for each square it can safely go to
constexpr Score rook_freedom = {5, 1};

// by row: how far the pawn has come
constexpr std::array<Score, 8> passed_pawn = {
    Score{0, 0}, Score{-5, 15}, Score{-40, 45}, Score{-35, 75}, Score{0, 85}, Score{15, 115}, Score{30, 75}, Score{0, 0},
};

// Bonus for each square, seen from White's side of the board.
constexpr std::array<int, 64> pawn_midgame = {
       0,    0,    0,    0,    0,    0,    0,    0, // row 8
      35,   35,   35,   35,   35,   35,   35,   35,
       0,    0,    5,   15,   15,    5,    0,    0,
     -10,    0,  -10,    0,    0,  -10,    0,  -10,
     -15,  -15,   -5,   10,   10,   -5,  -15,  -15,
     -15,   -5,  -20,  -15,  -15,  -20,   -5,  -15,
     -15,    0,  -15,  -30,  -30,  -15,    0,  -15,
       0,    0,    0,    0,    0,    0,    0,    0, // row 1
};

constexpr std::array<int, 64> pawn_endgame = {
       0,    0,    0,    0,    0,    0,    0,    0, // row 8
      40,   35,   35,   35,   35,   35,   35,   40,
       0,    5,    0,    5,    5,    0,    5,    0,
       5,    5,  -10,  -10,  -10,  -10,    5,    5,
      -5,   -5,  -20,  -10,  -10,  -20,   -5,   -5,
     -10,  -10,  -20,  -10,  -10,  -20,  -10,  -10,
     -10,   -5,  -10,  -35,  -35,  -10,   -5,  -10,
       0,    0,    0,    0,    0,    0,    0,    0, // row 1
};

constexpr std::array<int, 64> knight_squares = {
     -45,  -35,  -25,  -25,  -25,  -25,  -35,  -45, // row 8
     -35,  -15,    5,    5,    5,    5,  -15,  -35,
     -25,    5,   15,   20,   20,   15,    5,  -25,
     -25,   10,   25,   25,   25,   25,   10,  -25,
     -25,    5,   20,   20,   20,   20,    5,  -25,
     -25,    5,   10,   15,   15,   10,    5,  -25,
     -35,  -15,    0,    5,    5,    0,  -15,  -35,
     -45,  -30,  -25,  -25,  -25,  -25,  -30,  -45, // row 1
};

constexpr std::array<int, 64> bishop_squares = {
     -20,  -10,  -10,  -10,  -10,  -10,  -10,  -20, // row 8
     -10,    0,    0,    0,    0,    0,    0,  -10,
     -10,    0,    5,   10,   10,    5,    0,  -10,
     -10,    5,    5,   10,   10,    5,    5,  -10,
     -10,    0,   10,   10,   10,   10,    0,  -10,
     -10,    5,    5,   10,   10,    5,    5,  -10,
     -10,    5,    0,    0,    0,    0,    5,  -10,
     -20,  -10,  -10,  -10,  -10,  -10,  -10,  -20, // row 1
};

constexpr std::array<int, 64> rook_squares = {
       0,    0,    0,    0,    0,    0,    0,    0, // row 8
       5,   10,   10,   10,   10,   10,   10,    5,
      -5,    0,    0,    0,    0,    0,    0,   -5,
      -5,    0,    0,    0,    0,    0,    0,   -5,
      -5,    0,    0,    0,    0,    0,    0,   -5,
     -10,   -5,    0,    0,    0,    0,   -5,  -10,
     -10,    0,   -5,   -5,   -5,   -5,    0,  -10,
     -10,   -5,    0,    5,    5,    0,   -5,  -10, // row 1
};

constexpr std::array<int, 64> queen_squares = {
     -20,  -10,  -10,   -5,   -5,  -10,  -10,  -20, // row 8
     -10,    0,    0,    0,    0,    0,    0,  -10,
     -10,    0,    5,    5,    5,    5,    0,  -10,
      -5,    0,    5,    5,    5,    5,    0,   -5,
      -5,    5,    5,    5,    5,    5,    5,   -5,
     -10,    5,    5,    0,    0,    5,    5,  -10,
     -10,    0,    0,    0,    0,    0,    0,  -10,
     -20,  -10,  -10,   -5,   -5,  -10,  -10,  -20, // row 1
};

constexpr std::array<int, 64> king_midgame = {
     -30,  -40,  -40,  -50,  -50,  -40,  -40,  -30, // row 8
     -30,  -40,  -40,  -50,  -50,  -40,  -40,  -30,
     -30,  -40,  -40,  -55,  -55,  -40,  -40,  -30,
     -30,  -40,  -45,  -55,  -55,  -45,  -40,  -30,
     -20,  -30,  -35,  -45,  -45,  -35,  -30,  -20,
     -15,  -20,  -25,  -25,  -25,  -25,  -20,  -15,
      20,   15,   -5,  -10,  -10,   -5,   15,   20,
      20,   35,   10,   10,   10,   10,   35,   20, // row 1
};

constexpr std::array<int, 64> king_endgame = {
     -45,  -35,  -25,  -15,  -15,  -25,  -35,  -45, // row 8
     -25,  -15,   -5,    5,    5,   -5,  -15,  -25,
     -25,   -5,   25,   25,   25,   25,   -5,  -25,
     -25,   -5,   30,   35,   35,   30,   -5,  -25,
     -25,    0,   30,   30,   30,   30,    0,  -25,
     -25,   -5,   20,   25,   25,   20,   -5,  -25,
     -25,  -25,    5,    5,    5,    5,  -25,  -25,
     -45,  -25,  -25,  -25,  -25,  -25,  -25,  -45, // row 1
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

// the score of `own`, which moves up the board
inline Score side_score(const Side &own, const Side &enemy) {
    Score score;
    const auto add_square = [&](const int bonus) { score.add({bonus, bonus}); };

    score.add(pawn_value, std::popcount(own.pawns));
    score.add(knight_value, std::popcount(own.knights));
    score.add(bishop_value, std::popcount(own.bishops));
    score.add(rook_value, std::popcount(own.rooks));
    score.add(queen_value, std::popcount(own.queens));

    // the tables are written with row 8 on top, so ^ 56 turns our square into theirs
    for_each_square(own.pawns, [&](const int s) { score.add({pawn_midgame[s ^ 56], pawn_endgame[s ^ 56]}); });
    for_each_square(own.knights, [&](const int s) { add_square(knight_squares[s ^ 56]); });
    for_each_square(own.queens, [&](const int s) { add_square(queen_squares[s ^ 56]); });
    for_each_square(own.king, [&](const int s) { score.add({king_midgame[s ^ 56], king_endgame[s ^ 56]}); });

    const uint64_t all_pieces = own.all() | enemy.all();
    const uint64_t guarded = black_pawn_captures(enemy.pawns, ~uint64_t{0});
    const uint64_t safe = ~own.all() & ~guarded;
    for_each_square(own.bishops, [&](const int s) {
        add_square(bishop_squares[s ^ 56]);
        score.add(bishop_freedom, std::popcount(bishop_moves(s, all_pieces) & safe));
    });
    for_each_square(own.rooks, [&](const int s) {
        add_square(rook_squares[s ^ 56]);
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

    Score score = side_score(white, black);
    score.add(side_score(flip(black), flip(white)), -1);

    // 24 with every piece on the board, 0 with only kings and pawns
    const int small = std::popcount(white.knights | white.bishops | black.knights | black.bishops);
    const int rooks = std::popcount(white.rooks | black.rooks);
    const int queens = std::popcount(white.queens | black.queens);
    const int pieces_left = std::min(24, small + 2 * rooks + 4 * queens);

    return (score.midgame * pieces_left + score.endgame * (24 - pieces_left)) / 24;
}
