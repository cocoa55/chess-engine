#include <bit>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <numeric>
#include <vector>

namespace {
bool is_set(const uint64_t board, int square) { return board & (uint64_t{1} << square); }

uint64_t set_bit(const uint64_t board, const int square) { return board | (uint64_t{1} << square); }

uint64_t clear_bit(const uint64_t board, int square) { return board & ~(uint64_t{1} << square); }

uint64_t move_piece(uint64_t board, int from, int to) {
    board = clear_bit(board, from);
    return set_bit(board, to);
}

void print_board(const uint64_t board) {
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
    uint64_t en_passant = 0; // the square a pawn just jumped over, 0 if none
    uint64_t unmoved = 0;    // kings and rooks that haven't moved yet, for castling
};

Board starting_board() {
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

    return b;
}

uint64_t file_mask(const int column) {
    uint64_t mask = 0;
    for (int row{}; row < 8; row++) {
        mask = set_bit(mask, row * 8 + column);
    }
    return mask;
}

uint64_t knight_moves(const uint64_t knights) {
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

uint64_t king_moves(const uint64_t king) {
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

uint64_t white_pawn_step(const uint64_t pawns, const uint64_t empty) { return (pawns << 8) & empty; }

uint64_t white_pawn_double(const uint64_t pawns, const uint64_t empty) {
    const uint64_t at_start = pawns & 0xFF00;
    const uint64_t first = white_pawn_step(at_start, empty);
    return white_pawn_step(first, empty);
}

uint64_t white_pawn_captures(const uint64_t pawns, const uint64_t black_pieces) {
    const uint64_t a = file_mask(0);
    const uint64_t h = file_mask(7);

    const uint64_t right = (pawns & ~h) << 9;
    const uint64_t left = (pawns & ~a) << 7;
    return (left | right) & black_pieces;
}

uint64_t black_pawn_step(const uint64_t pawns, const uint64_t empty) { return (pawns >> 8) & empty; }

uint64_t black_pawn_double(const uint64_t pawns, const uint64_t empty) {
    const uint64_t at_start = pawns & (uint64_t{0xFF00} << 40); // rank 7
    const uint64_t first = black_pawn_step(at_start, empty);
    return black_pawn_step(first, empty);
}

uint64_t black_pawn_captures(const uint64_t pawns, const uint64_t white_pieces) {
    const uint64_t a = file_mask(0);
    const uint64_t h = file_mask(7);

    const uint64_t right = (pawns & ~h) >> 7;
    const uint64_t left = (pawns & ~a) >> 9;
    return (left | right) & white_pieces;
}

// walk one direction until we leave the board or hit a piece
uint64_t slide(const int square, const int row_step, const int column_step, const uint64_t all_pieces) {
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

uint64_t rook_moves(const int square, const uint64_t all_pieces) {
    return slide(square, 1, 0, all_pieces)     // up
           | slide(square, -1, 0, all_pieces)  // down
           | slide(square, 0, 1, all_pieces)   // right
           | slide(square, 0, -1, all_pieces); // left
}

uint64_t bishop_moves(const int square, const uint64_t all_pieces) {
    return slide(square, 1, 1, all_pieces)      // up right
           | slide(square, 1, -1, all_pieces)   // up left
           | slide(square, -1, 1, all_pieces)   // down right
           | slide(square, -1, -1, all_pieces); // down left
}

uint64_t queen_moves(const int square, const uint64_t all_pieces) {
    return rook_moves(square, all_pieces) | bishop_moves(square, all_pieces);
}

struct Move {
    int from;
    int to;
    char promotion = 0; // 'q', 'r', 'b' or 'n', 0 if none
};

void make_move(Board &b, const Move m) {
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

// true = check White's king, false = check Black's.
bool king_attacked(const Board &b, const bool white) {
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

    return pawn_hits != 0                                                                   // pawns
           || (knight_moves(enemy_knights) & king) != 0                                     // knights
           || (king_moves(enemy_king) & king) != 0                                          // king
           || (rook_moves(king_square, all_pieces) & (enemy_rooks | enemy_queen)) != 0      // rows and columns
           || (bishop_moves(king_square, all_pieces) & (enemy_bishops | enemy_queen)) != 0; // diagonals
}

// One loop per piece type, so it never asks which piece it's holding.
std::vector<Move> generate_moves(const Board &b) {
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

uint64_t perft(const Board &b, int depth) {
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
} // namespace
int main() {
    Board b = starting_board();

    const uint64_t white_pieces =
        b.white_pawns | b.white_rooks | b.white_knights | b.white_bishops | b.white_queen | b.white_king;

    print_board(bishop_moves(27, 0));
    std::cout << '\n';
    print_board(queen_moves(27, 0));
    print_board(knight_moves(b.white_knights) & ~white_pieces);

    std::cout << generate_moves(b).size() << '\n'; // White's opening moves

    make_move(b, {.from = 12, .to = 28});          // 1: e2 to e4
    std::cout << generate_moves(b).size() << '\n'; // Black's replies
    make_move(b, {.from = 51, .to = 35});          // 2: d7 to d5
    make_move(b, {.from = 28, .to = 35});          // 3: e4 takes d5

    print_board(b.white_pawns);
    std::cout << '\n';
    print_board(b.black_pawns);

    const Board start = starting_board();
    size_t total = 0;

    for (const Move m : generate_moves(start)) {
        Board next = start;
        make_move(next, m);
        total += generate_moves(next).size();
    }

    std::cout << total << '\n';
    std::cout << perft(start, 5) << '\n'; // should be 197281
    return 0;
}
