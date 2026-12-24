#pragma once

#include <array>
#include <bit>
#include <cstdint>
#include <iostream>

#include "inplacevector.hpp"
#include "squares.hpp"

constexpr bool is_set(const uint64_t board, int square) { return board & (uint64_t{1} << square); }

constexpr uint64_t set_bit(const uint64_t board, const int square) { return board | (uint64_t{1} << square); }

constexpr uint64_t clear_bit(const uint64_t board, int square) { return board & ~(uint64_t{1} << square); }

constexpr uint64_t move_piece(uint64_t board, int from, int to) {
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
    int quiet_moves = 0;     // moves in a row without a capture or a pawn move
    uint64_t en_passant = 0; // the square a pawn just jumped over, 0 if none
    uint64_t unmoved = 0;    // kings and rooks that haven't moved yet, for castling

    // kept up to date by make_move
    uint64_t hash = 0; // the fingerprint
    Score score;       // material and squares, above 0 = White is ahead
    int pieces_left = 0;
};

// the same order as in Board
enum Piece {
    white_pawn,
    white_rook,
    white_knight,
    white_bishop,
    white_queen,
    white_king,
    black_pawn,
    black_rook,
    black_knight,
    black_bishop,
    black_queen,
    black_king
};

// splitmix64: random numbers the compiler can make too, which std::mt19937_64 can't do
constexpr uint64_t next_random(uint64_t &state) {
    state += 0x9E3779B97F4A7C15;
    uint64_t z = state;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EB;
    return z ^ (z >> 31);
}

template <size_t Count> constexpr std::array<uint64_t, Count> make_keys(uint64_t seed) {
    std::array<uint64_t, Count> keys{};
    for (uint64_t &key : keys) {
        key = next_random(seed);
    }
    return keys;
}

constexpr std::array<std::array<uint64_t, 64>, 12> make_piece_keys() {
    std::array<std::array<uint64_t, 64>, 12> keys{};
    for (int piece = 0; piece < 12; piece++) {
        keys[piece] = make_keys<64>(piece);
    }
    return keys;
}

inline constexpr std::array<std::array<uint64_t, 64>, 12> piece_keys = make_piece_keys(); // [piece][square]
inline constexpr std::array<uint64_t, 4> castling_keys = make_keys<4>(12);
inline constexpr std::array<uint64_t, 8> en_passant_keys = make_keys<8>(13); // one per column
inline constexpr uint64_t black_to_move_key = make_keys<1>(14)[0];

// castling needs both the king and that rook, so a rook alone doesn't count
constexpr uint64_t castling_hash(const uint64_t unmoved) {
    constexpr std::array<uint64_t, 4> king_and_rook = {0x90, 0x11, uint64_t{0x90} << 56, uint64_t{0x11} << 56};
    uint64_t hash = 0;
    for (int i = 0; i < 4; i++) {
        if ((unmoved & king_and_rook[i]) == king_and_rook[i]) {
            hash ^= castling_keys[i];
        }
    }
    return hash;
}

// only counts if a pawn is standing next to the one that just jumped, ready to take it
constexpr uint64_t en_passant_hash(const Board &b) {
    if (b.en_passant == 0) {
        return 0;
    }
    const uint64_t jumper = b.white_to_move ? b.en_passant >> 8 : b.en_passant << 8;
    const uint64_t left = (jumper & ~uint64_t{0x0101010101010101}) >> 1;
    const uint64_t right = (jumper & ~uint64_t{0x8080808080808080}) << 1;
    const uint64_t pawns = b.white_to_move ? b.white_pawns : b.black_pawns;
    if ((pawns & (left | right)) == 0) {
        return 0;
    }
    return en_passant_keys[std::countr_zero(b.en_passant) % 8];
}

// the fingerprint from scratch, for a new board
constexpr uint64_t compute_hash(const Board &b) {
    uint64_t hash = 0;
    int piece = 0;
    for (uint64_t squares : {b.white_pawns, b.white_rooks, b.white_knights, b.white_bishops, b.white_queen,
                             b.white_king, b.black_pawns, b.black_rooks, b.black_knights, b.black_bishops,
                             b.black_queen, b.black_king}) {
        while (squares != 0) {
            const int square = std::countr_zero(squares);
            hash ^= piece_keys[piece][square];
            squares = clear_bit(squares, square);
        }
        piece++;
    }
    if (!b.white_to_move) {
        hash ^= black_to_move_key;
    }
    return hash ^ castling_hash(b.unmoved) ^ en_passant_hash(b);
}

// the material and square score from scratch, for a new board
constexpr Score compute_score(const Board &b) {
    Score score;
    int piece = 0;
    for (uint64_t squares : {b.white_pawns, b.white_rooks, b.white_knights, b.white_bishops, b.white_queen,
                             b.white_king, b.black_pawns, b.black_rooks, b.black_knights, b.black_bishops,
                             b.black_queen, b.black_king}) {
        while (squares != 0) {
            const int square = std::countr_zero(squares);
            score.add(piece_scores[piece][square]);
            squares = clear_bit(squares, square);
        }
        piece++;
    }
    return score;
}

// in the order of Piece. 24 in total with every piece on the board, 0 with only kings and pawns
constexpr std::array<int, 12> piece_weight = {0, 2, 1, 1, 4, 0, 0, 2, 1, 1, 4, 0};

constexpr int compute_pieces_left(const Board &b) {
    const int small = std::popcount(b.white_knights | b.white_bishops | b.black_knights | b.black_bishops);
    const int rooks = std::popcount(b.white_rooks | b.black_rooks);
    const int queens = std::popcount(b.white_queen | b.black_queen);
    return small + 2 * rooks + 4 * queens;
}

enum Promotion { no_promotion, to_queen, to_rook, to_bishop, to_knight };

// 2 bytes: from is the lowest 6 bits, to the next 6, then the promotion
struct Move {
    uint16_t bits;

    Move() = default;
    constexpr Move(const int from, const int to, const Promotion promotion = no_promotion)
        : bits(from | (to << 6) | (promotion << 12)) {}

    constexpr int from() const { return bits & 63; }
    constexpr int to() const { return (bits >> 6) & 63; }
    constexpr int promotion() const { return bits >> 12; }

    bool operator==(const Move &) const = default;
};

static_assert(sizeof(Move) == 2);

using MoveList = InplaceVector<Move, 256>;

constexpr Board starting_board() {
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
    b.hash = compute_hash(b);
    b.score = compute_score(b);
    b.pieces_left = compute_pieces_left(b);

    return b;
}
