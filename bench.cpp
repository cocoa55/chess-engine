// Compares the old generate_moves (A) with the one in main.cpp (B).
// Build and run: c++ -std=c++20 -O2 bench.cpp -o bench && ./bench
#define main chess_main // so we can use everything in main.cpp without running its main
#include "main.cpp"
#undef main

#include <algorithm>
#include <chrono>
#include <iomanip>
#include <string_view>
#include <utility>

namespace {

// Version A: the old generate_moves, one loop with an if/else chain. Version B is the one in main.cpp.
std::vector<Move> generate_moves_a(const Board &b) {
    const uint64_t white_pieces =
        b.white_pawns | b.white_rooks | b.white_knights | b.white_bishops | b.white_queen | b.white_king;
    const uint64_t black_pieces =
        b.black_pawns | b.black_rooks | b.black_knights | b.black_bishops | b.black_queen | b.black_king;
    const uint64_t all_pieces = white_pieces | black_pieces;
    const uint64_t own_pieces = b.white_to_move ? white_pieces : black_pieces;

    std::vector<Move> moves;
    uint64_t pieces = own_pieces;
    while (pieces != 0) {
        const int from = std::countr_zero(pieces);
        const uint64_t piece = set_bit(0, from); // a board with only this piece on it
        uint64_t squares = 0;

        if (piece & b.white_pawns) {
            squares = white_pawn_step(piece, ~all_pieces) | white_pawn_double(piece, ~all_pieces) |
                      white_pawn_captures(piece, black_pieces);
        } else if (piece & b.black_pawns) {
            squares = black_pawn_step(piece, ~all_pieces) | black_pawn_double(piece, ~all_pieces) |
                      black_pawn_captures(piece, white_pieces);
        } else if (piece & (b.white_knights | b.black_knights)) {
            squares = knight_moves(piece);
        } else if (piece & (b.white_bishops | b.black_bishops)) {
            squares = bishop_moves(from, all_pieces);
        } else if (piece & (b.white_rooks | b.black_rooks)) {
            squares = rook_moves(from, all_pieces);
        } else if (piece & (b.white_queen | b.black_queen)) {
            squares = queen_moves(from, all_pieces);
        } else {
            squares = king_moves(piece);
        }

        squares &= ~own_pieces; // can't land on your own pieces
        while (squares != 0) {
            const int to = std::countr_zero(squares);
            moves.push_back({.from = from, .to = to});
            squares = clear_bit(squares, to);
        }
        pieces = clear_bit(pieces, from);
    }
    return moves;
}

// Counts every sequence of `depth` moves, using whichever generator it's given.
template <auto generate> uint64_t count_sequences(const Board &b, const int depth) {
    const std::vector<Move> moves = generate(b);
    if (depth == 1)
        return moves.size();
    uint64_t total = 0;
    for (const Move m : moves) {
        Board next = b;
        make_move(next, m);
        total += count_sequences<generate>(next, depth - 1);
    }
    return total;
}

// A well-known busy test position: r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R
Board middlegame_board() {
    Board b;
    b.white_pawns = 0x000000081000E700;
    b.white_rooks = 0x0000000000000081;
    b.white_knights = 0x0000001000040000;
    b.white_bishops = 0x0000000000001800;
    b.white_queen = 0x0000000000200000;
    b.white_king = 0x0000000000000010;
    b.black_pawns = 0x002D500002800000;
    b.black_rooks = 0x8100000000000000;
    b.black_knights = 0x0000220000000000;
    b.black_bishops = 0x0040010000000000;
    b.black_queen = 0x0010000000000000;
    b.black_king = 0x1000000000000000;
    return b;
}

template <auto generate> double seconds(const Board &b, const int depth, uint64_t &count) {
    const auto start = std::chrono::steady_clock::now();
    count = count_sequences<generate>(b, depth);
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

double median(std::vector<double> times) {
    std::sort(times.begin(), times.end());
    return times[times.size() / 2];
}

bool compare(const std::string_view name, const Board &b, const int depth) {
    constexpr int kRuns = 11;
    std::vector<double> a_times;
    std::vector<double> b_times;
    uint64_t a_count = 0;
    uint64_t b_count = 0;
    for (int run = 0; run < kRuns; run++) {
        if (run % 2 == 0) { // swap who goes first, so neither always gets the warmer CPU
            a_times.push_back(seconds<generate_moves_a>(b, depth, a_count));
            b_times.push_back(seconds<generate_moves>(b, depth, b_count));
        } else {
            b_times.push_back(seconds<generate_moves>(b, depth, b_count));
            a_times.push_back(seconds<generate_moves_a>(b, depth, a_count));
        }
        if (a_count != b_count) {
            std::cout << name << ": the versions disagree! A " << a_count << ", B " << b_count << '\n';
            return false;
        }
    }
    std::cout << name << ", depth " << depth << " (" << a_count << " sequences, both agree)\n";
    for (const auto &[label, times] : {std::pair{"  A if/else chain ", a_times}, std::pair{"  B loop per piece", b_times}}) {
        const auto [low, high] = std::minmax_element(times.begin(), times.end());
        std::cout << std::fixed << std::setprecision(1) << label << "  median " << median(times) * 1000 << " ms   range "
                  << *low * 1000 << " to " << *high * 1000 << " ms\n";
    }
    std::cout << "  B takes " << median(b_times) / median(a_times) * 100 << "% of A's time\n";
    return true;
}

} // namespace

// ./bench compares both. ./bench a or ./bench b runs only that one, for perf or /usr/bin/time.
int main(const int argc, char **argv) {
    const std::string_view only = argc > 1 ? argv[1] : "";
    if (only == "a" || only == "b") {
        uint64_t total = 0;
        for (int run = 0; run < 5; run++) {
            total += only == "a" ? count_sequences<generate_moves_a>(starting_board(), 5)
                                 : count_sequences<generate_moves>(starting_board(), 5);
            total += only == "a" ? count_sequences<generate_moves_a>(middlegame_board(), 4)
                                 : count_sequences<generate_moves>(middlegame_board(), 4);
        }
        std::cout << only << ": " << total << '\n';
        return 0;
    }
    return compare("start", starting_board(), 5) && compare("middlegame", middlegame_board(), 4) ? 0 : 1;
}
