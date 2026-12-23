#pragma once

#include "board.hpp"

#include <bit>

// above 0 = White is ahead
inline int evaluate(const Board &b) {
    int score = 0;
    score += 1 * (std::popcount(b.white_pawns) - std::popcount(b.black_pawns));
    // knights 3, bishops 3, rooks 5, queen 9

    return score;
}
