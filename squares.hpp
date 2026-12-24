#pragma once

#include <array>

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
constexpr Score king_value = {0, 0}; // never captured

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

using SquareScores = std::array<Score, 64>;

// what a white piece is worth on each square. The tables have row 8 on top, so ^ 56 turns our square into theirs
constexpr SquareScores white_scores(const Score value, const std::array<int, 64> &midgame,
                                    const std::array<int, 64> &endgame) {
    SquareScores scores{};
    for (int square = 0; square < 64; square++) {
        scores[square] = {value.midgame + midgame[square ^ 56], value.endgame + endgame[square ^ 56]};
    }
    return scores;
}

constexpr std::array<SquareScores, 12> make_piece_scores() {
    std::array<SquareScores, 12> scores = {
        white_scores(pawn_value, pawn_midgame, pawn_endgame),
        white_scores(rook_value, rook_squares, rook_squares),
        white_scores(knight_value, knight_squares, knight_squares),
        white_scores(bishop_value, bishop_squares, bishop_squares),
        white_scores(queen_value, queen_squares, queen_squares),
        white_scores(king_value, king_midgame, king_endgame),
    };
    // Black's pieces are the same upside down, and count against White
    for (int piece = 0; piece < 6; piece++) {
        for (int square = 0; square < 64; square++) {
            scores[piece + 6][square].add(scores[piece][square ^ 56], -1);
        }
    }
    return scores;
}

inline constexpr std::array<SquareScores, 12> piece_scores = make_piece_scores(); // [piece][square], like piece_keys
