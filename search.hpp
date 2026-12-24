#pragma once

#include <algorithm>

#include "board.hpp"
#include "evaluate.hpp"
#include "moves.hpp"

inline uint64_t positions_searched = 0; // for ./chess bench

// the score of this board if both sides play their best for `depth` moves
inline int search(const Board &b, int depth, int alpha = -1'000'000, int beta = 1'000'000) {
    positions_searched++;
    if (depth == 0) {
        return evaluate(b);
    }
    int best = b.white_to_move ? -1'000'000 : 1'000'000; // worse than any real score
    bool has_move = false;
    for (const Move m : generate_moves(b)) {
        Board next = b;
        make_move(next, m);
        if (king_attacked(next, b.white_to_move)) {
            continue;
        }
        has_move = true; // this move is legal
        const int score = search(next, depth - 1, alpha, beta);
        if (b.white_to_move) {
            best = std::max(best, score);
            alpha = std::max(alpha, best);
        } else {
            best = std::min(best, score);
            beta = std::min(beta, best);
        }
        if (alpha >= beta) {
            break;
        }
    }
    // no legal moves and not in check is stalemate, a draw
    if (!has_move && !king_attacked(b, b.white_to_move)) {
        return 0;
    }
    return best;
}

// the move that leads to the best score, looking `depth` moves ahead
inline Move best_move(const Board &b, int depth) {
    int best = 0;
    int alpha = -1'000'000;
    int beta = 1'000'000;
    Move chosen{};
    bool has_move = false;
    for (const Move m : generate_moves(b)) {
        Board next = b;
        make_move(next, m);
        if (king_attacked(next, b.white_to_move)) {
            continue;
        }
        const int score = search(next, depth - 1, alpha, beta);
        const bool better = b.white_to_move ? score > best : score < best;
        if (!has_move || better) { // always take the first legal move, even if it loses
            best = score;
            chosen = m;
        }
        has_move = true;
        if (b.white_to_move) {
            alpha = std::max(alpha, best);
        } else {
            beta = std::min(beta, best);
        }
    }
    return chosen;
}
