#pragma once

#include <bit>

#include "board.hpp"
#include "network.hpp"

// above 0 = White is ahead
inline int evaluate(const Board &b) {
    const uint64_t all_pieces = b.white_pawns | b.white_rooks | b.white_knights | b.white_bishops | b.white_queen |
                                b.white_king | b.black_pawns | b.black_rooks | b.black_knights | b.black_bishops |
                                b.black_queen | b.black_king;
    const int score = network_score(b.sums, b.white_to_move, std::popcount(all_pieces));
    return b.white_to_move ? score : -score;
}
