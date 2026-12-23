#include "board.hpp"
#include "evaluate.hpp"
#include "moves.hpp"
#include "search.hpp"
#include <iostream>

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
    std::cout << search(start, 4) << '\n';
    const Move best = best_move(start, 4);
    std::cout << best.from << " to " << best.to << '\n';
    return 0;
}
