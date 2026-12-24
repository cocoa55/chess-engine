#pragma once

#include "board.hpp"
#include "magic_numbers.hpp"

#include <array>
#include <bit>
#include <cassert>
#include <iostream>
#include <random>
#include <vector>

// walk one direction until we leave the board or hit a piece
constexpr uint64_t slide(const int square, const int row_step, const int column_step, const uint64_t all_pieces) {
    uint64_t moves = 0;
    int row = square / 8 + row_step;
    int column = square % 8 + column_step;

    while (row >= 0 && row < 8 && column >= 0 && column < 8) {
        const int target = row * 8 + column;
        moves = set_bit(moves, target);
        if (is_set(all_pieces, target))
            break; // hit something, stop here
        row += row_step;
        column += column_step;
    }
    return moves;
}

// the slow versions, only used to fill the tables
constexpr uint64_t slow_rook_moves(const int square, const uint64_t all_pieces) {
    return slide(square, 1, 0, all_pieces)     // up
           | slide(square, -1, 0, all_pieces)  // down
           | slide(square, 0, 1, all_pieces)   // right
           | slide(square, 0, -1, all_pieces); // left
}

constexpr uint64_t slow_bishop_moves(const int square, const uint64_t all_pieces) {
    return slide(square, 1, 1, all_pieces)      // up right
           | slide(square, 1, -1, all_pieces)   // up left
           | slide(square, -1, 1, all_pieces)   // down right
           | slide(square, -1, -1, all_pieces); // down left
}

using SlowMoves = uint64_t (*)(int square, uint64_t all_pieces);
using Tables = std::array<std::vector<uint64_t>, 64>;

// the squares where a piece can get in the way: the lines without their end squares
constexpr std::array<uint64_t, 64> make_masks(const SlowMoves slow_moves) {
    std::array<uint64_t, 64> masks{};
    for (int square = 0; square < 64; square++) {
        const uint64_t own_row = uint64_t{0xFF} << (square / 8 * 8);
        const uint64_t own_column = uint64_t{0x0101010101010101} << (square % 8);
        const uint64_t end_rows = 0xFF000000000000FF & ~own_row;
        const uint64_t end_columns = 0x8181818181818181 & ~own_column;
        masks[square] = slow_moves(square, 0) & ~(end_rows | end_columns);
    }
    return masks;
}

// a mask with 10 squares needs a 10-bit index, so shift by 64 - 10
constexpr std::array<int, 64> make_shifts(const std::array<uint64_t, 64> &masks) {
    std::array<int, 64> shifts{};
    for (int square = 0; square < 64; square++) {
        shifts[square] = 64 - std::popcount(masks[square]);
    }
    return shifts;
}

// every way the squares in a mask can be filled, and the moves for each one
struct Patterns {
    std::vector<uint64_t> blockers;
    std::vector<uint64_t> moves;
};

inline Patterns make_patterns(const int square, const uint64_t mask, const SlowMoves slow_moves) {
    Patterns patterns;
    uint64_t blockers = 0;
    do {
        patterns.blockers.push_back(blockers);
        patterns.moves.push_back(slow_moves(square, blockers));
        blockers = (blockers - mask) & mask; // next pattern, back to 0 after the last one
    } while (blockers != 0);
    return patterns;
}

// false if two patterns with different moves land in the same slot
inline bool fill_table(std::vector<uint64_t> &table, const Patterns &patterns, const uint64_t magic, const int shift) {
    table.assign(patterns.blockers.size(), 0); // 0 = free slot, a rook or bishop always has a move
    for (size_t i = 0; i < patterns.blockers.size(); i++) {
        uint64_t &slot = table[(patterns.blockers[i] * magic) >> shift];
        if (slot != 0 && slot != patterns.moves[i])
            return false;
        slot = patterns.moves[i];
    }
    return true;
}

inline Tables make_tables(const std::array<uint64_t, 64> &masks, const std::array<uint64_t, 64> &magics,
                          const std::array<int, 64> &shifts, const SlowMoves slow_moves) {
    Tables tables;
    for (int square = 0; square < 64; square++) {
        const Patterns patterns = make_patterns(square, masks[square], slow_moves);
        [[maybe_unused]] const bool works = fill_table(tables[square], patterns, magics[square], shifts[square]);
        assert(works);
    }
    return tables;
}

// filled from top to bottom at startup, so keep this order
inline constexpr std::array<uint64_t, 64> rook_mask = make_masks(slow_rook_moves);
inline constexpr std::array<int, 64> rook_shift = make_shifts(rook_mask);
inline const Tables rook_table = make_tables(rook_mask, rook_magic, rook_shift, slow_rook_moves);

inline constexpr std::array<uint64_t, 64> bishop_mask = make_masks(slow_bishop_moves);
inline constexpr std::array<int, 64> bishop_shift = make_shifts(bishop_mask);
inline const Tables bishop_table = make_tables(bishop_mask, bishop_magic, bishop_shift, slow_bishop_moves);

inline uint64_t rook_moves(const int square, const uint64_t all_pieces) {
    const uint64_t blockers = all_pieces & rook_mask[square];
    const uint64_t index = (blockers * rook_magic[square]) >> rook_shift[square];
    return rook_table[square][index];
}

inline uint64_t bishop_moves(const int square, const uint64_t all_pieces) {
    const uint64_t blockers = all_pieces & bishop_mask[square];
    const uint64_t index = (blockers * bishop_magic[square]) >> bishop_shift[square];
    return bishop_table[square][index];
}

inline void find_magics(const char *name, const std::array<uint64_t, 64> &masks, const std::array<int, 64> &shifts,
                        const SlowMoves slow_moves) {
    std::mt19937_64 random(1); // fixed seed, so it finds the same numbers every time
    std::vector<uint64_t> table;

    std::cout << "\ninline constexpr std::array<uint64_t, 64> " << name << " = {\n";
    for (int square = 0; square < 64; square++) {
        const Patterns patterns = make_patterns(square, masks[square], slow_moves);
        uint64_t magic = 0;
        do {
            magic = random() & random() & random(); // numbers with few 1 bits work more often
        } while (!fill_table(table, patterns, magic, shifts[square]));
        std::cout << "    0x" << std::hex << magic << std::dec << ",\n";
    }
    std::cout << "};\n";
}

// ./chess magics prints magic_numbers.hpp
inline void print_magics() {
    std::cout << "#pragma once\n\n// found by ./chess magics\n\n#include <array>\n#include <cstdint>\n";
    find_magics("rook_magic", rook_mask, rook_shift, slow_rook_moves);
    find_magics("bishop_magic", bishop_mask, bishop_shift, slow_bishop_moves);
}
