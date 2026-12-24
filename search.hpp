#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

#include "board.hpp"
#include "evaluate.hpp"
#include "moves.hpp"

inline uint64_t positions_searched = 0; // for ./chess bench

constexpr int infinity = 1'000'000; // beyond any real score
constexpr int mate = 900'000;       // mate - ply when White mates, -mate + ply when Black does

constexpr bool is_capture(const Board &b, const Move m) {
    const uint64_t white_pieces =
        b.white_pawns | b.white_rooks | b.white_knights | b.white_bishops | b.white_queen | b.white_king;
    const uint64_t black_pieces =
        b.black_pawns | b.black_rooks | b.black_knights | b.black_bishops | b.black_queen | b.black_king;
    const bool is_pawn = is_set(b.white_pawns | b.black_pawns, m.from);
    return is_set(white_pieces | black_pieces, m.to) || (is_pawn && is_set(b.en_passant, m.to));
}

// only for sorting captures: pawn 1, knight 2, bishop 3, rook 4, queen 5, king 6
constexpr int piece_rank(const Board &b, const int square) {
    return 1 * is_set(b.white_pawns | b.black_pawns, square) +
           2 * is_set(b.white_knights | b.black_knights, square) +
           3 * is_set(b.white_bishops | b.black_bishops, square) +
           4 * is_set(b.white_rooks | b.black_rooks, square) +
           5 * is_set(b.white_queen | b.black_queen, square) +
           6 * is_set(b.white_king | b.black_king, square);
}

// only the captures, best first: take the biggest piece, using the smallest piece
inline MoveList sorted_captures(const Board &b, const MoveList &moves) {
    Move sorted[256];
    int scores[256];
    int count = 0;
    for (const Move m : moves) {
        if (!is_capture(b, m)) {
            continue;
        }
        const int score = 10 * piece_rank(b, m.to) - piece_rank(b, m.from);
        int i = count;
        while (i > 0 && scores[i - 1] < score) { // slide worse captures back one place
            sorted[i] = sorted[i - 1];
            scores[i] = scores[i - 1];
            i--;
        }
        sorted[i] = m;
        scores[i] = score;
        count++;
    }

    MoveList captures;
    for (int i = 0; i < count; i++) {
        captures.push_back(sorted[i]);
    }
    return captures;
}

// the captures, then everything else
inline MoveList sorted_moves(const Board &b) {
    const MoveList moves = generate_moves(b);
    MoveList sorted = sorted_captures(b, moves);
    for (const Move m : moves) {
        if (!is_capture(b, m)) {
            sorted.push_back(m);
        }
    }
    return sorted;
}

// finish the trades: only captures, until nobody wants to take any more
inline int search_captures(const Board &b, int alpha, int beta) {
    positions_searched++;
    int best = evaluate(b); // nobody has to capture, so start from the score as it stands
    if (b.white_to_move) {
        alpha = std::max(alpha, best);
    } else {
        beta = std::min(beta, best);
    }
    if (alpha >= beta) {
        return best;
    }
    for (const Move m : sorted_captures(b, generate_moves(b))) {
        Board next = b;
        make_move(next, m);
        if (king_attacked(next, b.white_to_move)) {
            continue;
        }
        const int score = search_captures(next, alpha, beta);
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
    return best;
}

// history = the hash of every position before this one: the real game, then the moves being tried
inline bool is_draw(const Board &b, const std::vector<uint64_t> &history) {
    if (b.quiet_moves >= 100 && !king_attacked(b, b.white_to_move)) { // in check, it could be mate
        return true;
    }
    // look back 4, 6, 8... moves, but not past a capture or pawn move: those can't be undone
    const int furthest = std::min<int>(b.quiet_moves, history.size());
    for (int back = 4; back <= furthest; back += 2) {
        if (history[history.size() - back] == b.hash) {
            return true; // seeing it once before is enough: whoever repeated it can do it again
        }
    }
    return false;
}

// the score of this board if both sides play their best for `depth` moves
// ply = how many moves this is past the position on the real board
inline int search(const Board &b, int depth, std::vector<uint64_t> &history, int alpha = -infinity,
                  int beta = infinity, int ply = 0) {
    if (is_draw(b, history)) {
        return 0;
    }
    if (depth == 0) {
        return search_captures(b, alpha, beta);
    }
    positions_searched++;
    int best = b.white_to_move ? -infinity : infinity; // worse than any real score
    bool has_move = false;
    history.push_back(b.hash);
    for (const Move m : sorted_moves(b)) {
        Board next = b;
        make_move(next, m);
        if (king_attacked(next, b.white_to_move)) {
            continue;
        }
        has_move = true; // this move is legal
        const int score = search(next, depth - 1, history, alpha, beta, ply + 1);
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
    history.pop_back();
    if (!has_move) {
        if (!king_attacked(b, b.white_to_move)) {
            return 0; // stalemate, a draw
        }
        return b.white_to_move ? -mate + ply : mate - ply; // checkmate, the sooner the better
    }
    return best;
}

// the move that leads to the best score, looking `depth` moves ahead
inline Move best_move(const Board &b, int depth, std::vector<uint64_t> history = {}) {
    int best = 0;
    int alpha = -infinity;
    int beta = infinity;
    Move chosen{};
    bool has_move = false;
    history.push_back(b.hash);
    for (const Move m : sorted_moves(b)) {
        Board next = b;
        make_move(next, m);
        if (king_attacked(next, b.white_to_move)) {
            continue;
        }
        const int score = search(next, depth - 1, history, alpha, beta, 1);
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
