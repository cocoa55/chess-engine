#pragma once

#include <bit>
#include <cstdint>

// one position to learn from, in 32 bytes
struct Position {
    uint64_t occupied;  // the squares that have a piece
    uint8_t pieces[16]; // which piece, 4 bits each, in the order of the squares
    int16_t score;      // what the search said, above 0 = White is ahead
    int8_t result;      // how the game ended: 1 White won, 0 draw, -1 Black won
    bool white_to_move;
    bool can_castle;
    uint8_t unused;
    uint16_t game; // positions from the same game have the same number
};

static_assert(sizeof(Position) == 32);

template <typename Function> void for_each_piece(const Position &p, const Function function) {
    int i = 0;
    for (uint64_t left = p.occupied; left != 0; left &= left - 1) {
        function(p.pieces[i / 2] >> (i % 2 * 4) & 15, std::countr_zero(left));
        i++;
    }
}
