#pragma once

#include "board.hpp"

#include <bit>

// above 0 = White is ahead
inline int evaluate(const Board &b) {
    int score = 0;
    score += 1 * (std::popcount(b.white_pawns) - std::popcount(b.black_pawns));
    score += 3 * (std::popcount(b.white_knights) - std::popcount(b.black_knights));
    score += 3 * (std::popcount(b.white_bishops) - std::popcount(b.black_bishops));
    score += 5 * (std::popcount(b.white_rooks) - std::popcount(b.black_rooks));
    score += 9 * (std::popcount(b.white_queen) - std::popcount(b.black_queen));

    return score;
}
