#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

#ifdef __aarch64__
#include <arm_neon.h>
#endif

#include "network_weights.hpp"

// The first layer of the network, added up piece by piece, so a move only has to change the pieces it touches.
// Both sides get their own sums: each sees the board from its own end, with its own pieces first.
struct Neurons {
    std::array<int16_t, neurons> white;
    std::array<int16_t, neurons> black;
};

constexpr const int16_t *weights_for_white(const int piece, const int square) {
    return piece_weights[piece * 64 + square];
}

// swap the colours and turn the board upside down
constexpr const int16_t *weights_for_black(const int piece, const int square) {
    return piece_weights[(piece + 6) % 12 * 64 + (square ^ 56)];
}

constexpr void add_piece(Neurons &sums, const int piece, const int square) {
    const int16_t *white = weights_for_white(piece, square);
    const int16_t *black = weights_for_black(piece, square);
    for (int i = 0; i < neurons; i++) {
        sums.white[i] += white[i];
        sums.black[i] += black[i];
    }
}

constexpr void remove_piece(Neurons &sums, const int piece, const int square) {
    const int16_t *white = weights_for_white(piece, square);
    const int16_t *black = weights_for_black(piece, square);
    for (int i = 0; i < neurons; i++) {
        sums.white[i] -= white[i];
        sums.black[i] -= black[i];
    }
}

// the same as remove_piece and then add_piece, but only going over the sums once
constexpr void move_piece(Neurons &sums, const int piece, const int from, const int to) {
    const int16_t *white_from = weights_for_white(piece, from);
    const int16_t *white_to = weights_for_white(piece, to);
    const int16_t *black_from = weights_for_black(piece, from);
    const int16_t *black_to = weights_for_black(piece, to);
    for (int i = 0; i < neurons; i++) {
        sums.white[i] += white_to[i] - white_from[i];
        sums.black[i] += black_to[i] - black_from[i];
    }
}

#ifdef __aarch64__ // 64-bit Arm, like Apple's chips: 8 numbers at a time
static_assert(neurons % 8 == 0);

inline int output_half(const std::array<int16_t, neurons> &sums, const int16_t *weights) {
    const int16x8_t zero = vdupq_n_s16(0);
    const int16x8_t limit = vdupq_n_s16(full);
    int32x4_t low = vdupq_n_s32(0);
    int32x4_t high = vdupq_n_s32(0);
    for (int i = 0; i < neurons; i += 8) {
        int16x8_t x = vld1q_s16(sums.data() + i);
        x = vmaxq_s16(x, zero);
        x = vminq_s16(x, limit);
        x = vmulq_s16(x, x); // full is 181, the biggest number whose square still fits

        const int16x8_t w = vld1q_s16(weights + i);
        low = vmlal_s16(low, vget_low_s16(x), vget_low_s16(w));
        high = vmlal_high_s16(high, x, w);
    }
    return vaddvq_s32(vaddq_s32(low, high));
}
#else
constexpr int output_half(const std::array<int16_t, neurons> &sums, const int16_t *weights) {
    int total = 0;
    for (int i = 0; i < neurons; i++) {
        const int16_t on = std::clamp<int16_t>(sums[i], 0, full);
        const int16_t squared = on * on; // full is 181, the biggest number whose square still fits
        total += squared * weights[i];
    }
    return total;
}
#endif

// in hundredths of a pawn, above 0 = the side to move is ahead
inline int network_score(const Neurons &sums, const bool white_to_move, const int pieces) {
    const int set = (pieces - 1) * output_sets / 32;
    const auto &own = white_to_move ? sums.white : sums.black;
    const auto &enemy = white_to_move ? sums.black : sums.white;
    const int total = output_half(own, output_weights[set][0]) + output_half(enemy, output_weights[set][1]);
    return (total / full + output_start[set]) * output_scale / (full * output_one);
}
