#pragma once

#include "board.hpp"

#include <array>
#include <bit>
#include <cstdlib>
#include <numeric>
#include <vector>

inline uint64_t file_mask(const int column) {
    uint64_t mask = 0;
    for (int row{}; row < 8; row++) {
        mask = set_bit(mask, row * 8 + column);
    }
    return mask;
}

inline uint64_t knight_moves(const uint64_t knights) {
    const uint64_t a = file_mask(0);
    const uint64_t b = file_mask(1);
    const uint64_t g = file_mask(6);
    const uint64_t h = file_mask(7);

    uint64_t moves = 0;
    moves |= (knights & ~h) << 17;       // 2 up, 1 right
    moves |= (knights & ~(g | h)) << 10; // 1 up, 2 right
    moves |= (knights & ~a) << 15;       // 2 up, 1 left
    moves |= (knights & ~(a | b)) << 6;  // 1 up, 2 left
    moves |= (knights & ~h) >> 15;       // 2 down, 1 right
    moves |= (knights & ~(g | h)) >> 6;  // 1 down, 2 right
    moves |= (knights & ~a) >> 17;       // 2 down, 1 left
    moves |= (knights & ~(a | b)) >> 10; // 1 down, 2 left
    return moves;
}

inline uint64_t king_moves(const uint64_t king) {
    const uint64_t a = file_mask(0);
    const uint64_t h = file_mask(7);

    uint64_t moves = 0;
    moves |= king << 8;        // up
    moves |= king >> 8;        // down
    moves |= (king & ~h) << 1; // right
    moves |= (king & ~a) >> 1; // left
    moves |= (king & ~h) << 9; // up right
    moves |= (king & ~a) << 7; // up left
    moves |= (king & ~h) >> 7; // down right
    moves |= (king & ~a) >> 9; // down left
    return moves;
}

inline uint64_t white_pawn_step(const uint64_t pawns, const uint64_t empty) { return (pawns << 8) & empty; }

inline uint64_t white_pawn_double(const uint64_t pawns, const uint64_t empty) {
    const uint64_t at_start = pawns & 0xFF00;
    const uint64_t first = white_pawn_step(at_start, empty);
    return white_pawn_step(first, empty);
}

inline uint64_t white_pawn_captures(const uint64_t pawns, const uint64_t black_pieces) {
    const uint64_t a = file_mask(0);
    const uint64_t h = file_mask(7);

    const uint64_t right = (pawns & ~h) << 9;
    const uint64_t left = (pawns & ~a) << 7;
    return (left | right) & black_pieces;
}

inline uint64_t black_pawn_step(const uint64_t pawns, const uint64_t empty) { return (pawns >> 8) & empty; }

inline uint64_t black_pawn_double(const uint64_t pawns, const uint64_t empty) {
    const uint64_t at_start = pawns & (uint64_t{0xFF00} << 40); // rank 7
    const uint64_t first = black_pawn_step(at_start, empty);
    return black_pawn_step(first, empty);
}

inline uint64_t black_pawn_captures(const uint64_t pawns, const uint64_t white_pieces) {
    const uint64_t a = file_mask(0);
    const uint64_t h = file_mask(7);

    const uint64_t right = (pawns & ~h) >> 7;
    const uint64_t left = (pawns & ~a) >> 9;
    return (left | right) & white_pieces;
}

// walk one direction until we leave the board or hit a piece
inline uint64_t slide(const int square, const int row_step, const int column_step, const uint64_t all_pieces) {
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

inline uint64_t rook_moves(const int square, const uint64_t all_pieces) {
    return slide(square, 1, 0, all_pieces)     // up
           | slide(square, -1, 0, all_pieces)  // down
           | slide(square, 0, 1, all_pieces)   // right
           | slide(square, 0, -1, all_pieces); // left
}

inline uint64_t bishop_moves(const int square, const uint64_t all_pieces) {
    return slide(square, 1, 1, all_pieces)      // up right
           | slide(square, 1, -1, all_pieces)   // up left
           | slide(square, -1, 1, all_pieces)   // down right
           | slide(square, -1, -1, all_pieces); // down left
}

inline uint64_t queen_moves(const int square, const uint64_t all_pieces) {
    return rook_moves(square, all_pieces) | bishop_moves(square, all_pieces);
}

inline void make_move(Board &b, const Move m) {
    const bool white = b.white_to_move;
    const bool is_pawn = is_set(b.white_pawns | b.black_pawns, m.from);
    const bool is_king = is_set(b.white_king | b.black_king, m.from);

    for (uint64_t *pieces :
         {&b.white_pawns, &b.white_rooks, &b.white_knights, &b.white_bishops, &b.white_queen, &b.white_king,
          &b.black_pawns, &b.black_rooks, &b.black_knights, &b.black_bishops, &b.black_queen, &b.black_king}) {
        *pieces = clear_bit(*pieces, m.to); // captured
        if (is_set(*pieces, m.from)) {
            *pieces = move_piece(*pieces, m.from, m.to); // moved
        }
    }

    // en passant: the captured pawn is one row behind the landing square
    if (is_pawn && is_set(b.en_passant, m.to)) {
        if (white) {
            b.black_pawns = clear_bit(b.black_pawns, m.to - 8);
        } else {
            b.white_pawns = clear_bit(b.white_pawns, m.to + 8);
        }
    }
    const bool jumped_two = is_pawn && std::abs(m.to - m.from) == 16;
    b.en_passant = jumped_two ? set_bit(0, std::midpoint(m.from, m.to)) : 0;

    // promotion: swap the pawn for the new piece
    if (m.promotion != 0) {
        const uint64_t square = set_bit(0, m.to);
        (white ? b.white_pawns : b.black_pawns) &= ~square;
        switch (m.promotion) {
        case 'q': (white ? b.white_queen : b.black_queen) |= square; break;
        case 'r': (white ? b.white_rooks : b.black_rooks) |= square; break;
        case 'b': (white ? b.white_bishops : b.black_bishops) |= square; break;
        case 'n': (white ? b.white_knights : b.black_knights) |= square; break;
        }
    }

    // castling: the king moved two squares, so the rook jumps to his other side
    if (is_king && std::abs(m.to - m.from) == 2) {
        uint64_t &rooks = white ? b.white_rooks : b.black_rooks;
        if (m.to > m.from) {
            rooks = move_piece(rooks, m.to + 1, m.to - 1); // h to f
        } else {
            rooks = move_piece(rooks, m.to - 2, m.to + 1); // a to d
        }
    }
    // a piece that left its square has moved, and a piece that got captured is gone
    b.unmoved = clear_bit(clear_bit(b.unmoved, m.from), m.to);

    b.white_to_move = !b.white_to_move;
}

// rook_lines[square] is every square on the same row and column.
// Sliding is slow, so we do it once per square when the program starts, then just look it up.
inline std::array<uint64_t, 64> make_rook_lines() {
    std::array<uint64_t, 64> lines{};
    for (int square = 0; square < 64; square++) {
        lines[square] = rook_moves(square, 0); // 0 = empty board
    }
    return lines;
}

// bishop_lines[square] is the same for the diagonals.
inline std::array<uint64_t, 64> make_bishop_lines() {
    std::array<uint64_t, 64> lines{};
    for (int square = 0; square < 64; square++) {
        lines[square] = bishop_moves(square, 0);
    }
    return lines;
}

inline const std::array<uint64_t, 64> rook_lines = make_rook_lines();
inline const std::array<uint64_t, 64> bishop_lines = make_bishop_lines();

// true = check White's king, false = check Black's.
inline bool king_attacked(const Board &b, const bool white) {
    const uint64_t all_pieces = b.white_pawns | b.white_rooks | b.white_knights | b.white_bishops | b.white_queen |
                                b.white_king | b.black_pawns | b.black_rooks | b.black_knights | b.black_bishops |
                                b.black_queen | b.black_king;

    const uint64_t king = white ? b.white_king : b.black_king;
    const int king_square = std::countr_zero(king);

    const uint64_t enemy_knights = white ? b.black_knights : b.white_knights;
    const uint64_t enemy_bishops = white ? b.black_bishops : b.white_bishops;
    const uint64_t enemy_rooks = white ? b.black_rooks : b.white_rooks;
    const uint64_t enemy_queen = white ? b.black_queen : b.white_queen;
    const uint64_t enemy_king = white ? b.black_king : b.white_king;

    // pawns capture in different directions, so each colour has its own function
    const uint64_t pawn_hits =
        white ? black_pawn_captures(b.black_pawns, king) : white_pawn_captures(b.white_pawns, king);

    // only slide if an enemy piece is on the king's lines at all
    return pawn_hits != 0                                // pawns
           || (knight_moves(enemy_knights) & king) != 0  // knights
           || (king_moves(enemy_king) & king) != 0       // king
           || ((rook_lines[king_square] & (enemy_rooks | enemy_queen)) != 0 && // rows and columns
               (rook_moves(king_square, all_pieces) & (enemy_rooks | enemy_queen)) != 0)
           || ((bishop_lines[king_square] & (enemy_bishops | enemy_queen)) != 0 && // diagonals
               (bishop_moves(king_square, all_pieces) & (enemy_bishops | enemy_queen)) != 0);
}

// One loop per piece type, so it never asks which piece it's holding.
inline std::vector<Move> generate_moves(const Board &b) {
    const uint64_t white_pieces =
        b.white_pawns | b.white_rooks | b.white_knights | b.white_bishops | b.white_queen | b.white_king;
    const uint64_t black_pieces =
        b.black_pawns | b.black_rooks | b.black_knights | b.black_bishops | b.black_queen | b.black_king;
    const uint64_t all_pieces = white_pieces | black_pieces;
    const bool white = b.white_to_move;
    const uint64_t own_pieces = white ? white_pieces : black_pieces;

    std::vector<Move> moves;
    const auto add_moves = [&](const int from, uint64_t squares) {
        squares &= ~own_pieces;
        while (squares != 0) {
            const int to = std::countr_zero(squares);
            moves.push_back({.from = from, .to = to});
            squares = clear_bit(squares, to);
        }
    };

    uint64_t pawns = white ? b.white_pawns : b.black_pawns;
    while (pawns != 0) {
        const int from = std::countr_zero(pawns);
        const uint64_t pawn = set_bit(0, from);
        const uint64_t squares =
            white ? white_pawn_step(pawn, ~all_pieces) | white_pawn_double(pawn, ~all_pieces) |
                        white_pawn_captures(pawn, black_pieces | b.en_passant)
                  : black_pawn_step(pawn, ~all_pieces) | black_pawn_double(pawn, ~all_pieces) |
                        black_pawn_captures(pawn, white_pieces | b.en_passant);

        const uint64_t last_rows = 0xFF000000000000FF;
        add_moves(from, squares & ~last_rows);

        uint64_t promotions = squares & last_rows;
        while (promotions != 0) {
            const int to = std::countr_zero(promotions);
            for (const char piece : {'q', 'r', 'b', 'n'}) {
                moves.push_back({.from = from, .to = to, .promotion = piece});
            }
            promotions = clear_bit(promotions, to);
        }
        pawns = clear_bit(pawns, from);
    }

    uint64_t knights = white ? b.white_knights : b.black_knights;
    while (knights != 0) {
        const int from = std::countr_zero(knights);
        add_moves(from, knight_moves(set_bit(0, from)));
        knights = clear_bit(knights, from);
    }

    uint64_t bishops = white ? b.white_bishops : b.black_bishops;
    while (bishops != 0) {
        const int from = std::countr_zero(bishops);
        add_moves(from, bishop_moves(from, all_pieces));
        bishops = clear_bit(bishops, from);
    }

    uint64_t rooks = white ? b.white_rooks : b.black_rooks;
    while (rooks != 0) {
        const int from = std::countr_zero(rooks);
        add_moves(from, rook_moves(from, all_pieces));
        rooks = clear_bit(rooks, from);
    }

    uint64_t queens = white ? b.white_queen : b.black_queen;
    while (queens != 0) {
        const int from = std::countr_zero(queens);
        add_moves(from, queen_moves(from, all_pieces));
        queens = clear_bit(queens, from);
    }

    uint64_t kings = white ? b.white_king : b.black_king;
    while (kings != 0) {
        const int from = std::countr_zero(kings);
        add_moves(from, king_moves(set_bit(0, from)));
        kings = clear_bit(kings, from);
    }

    // castling: the king and rook haven't moved, the squares between them are empty,
    // and the king isn't attacked where he is or on the square he crosses
    const int home = white ? 4 : 60;
    const auto safe = [&](const int square) {
        Board moved = b;
        (white ? moved.white_king : moved.black_king) = set_bit(0, square);
        return !king_attacked(moved, white);
    };
    if (is_set(b.unmoved, home)) {
        const uint64_t right = set_bit(0, home + 1) | set_bit(0, home + 2);
        const uint64_t left = set_bit(0, home - 1) | set_bit(0, home - 2) | set_bit(0, home - 3);
        if (is_set(b.unmoved, home + 3) && (all_pieces & right) == 0 && safe(home) && safe(home + 1)) {
            moves.push_back({.from = home, .to = home + 2});
        }
        if (is_set(b.unmoved, home - 4) && (all_pieces & left) == 0 && safe(home) && safe(home - 1)) {
            moves.push_back({.from = home, .to = home - 2});
        }
    }
    return moves;
}

inline uint64_t perft(const Board &b, int depth) {
    if (depth == 0) {
        return 1;
    }
    uint64_t total = 0;
    for (const Move m : generate_moves(b)) {
        Board next = b;
        make_move(next, m);
        if (king_attacked(next, b.white_to_move))
            continue;
        total += perft(next, depth - 1);
    }
    return total;
}
