#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <thread>
#include <vector>

#include "board.hpp"
#include "evaluate.hpp"
#include "hashtable.hpp"
#include "moves.hpp"

constexpr int infinity = 1'000'000; // beyond any real score
constexpr int mate = 900'000;       // mate - ply when White mates, -mate + ply when Black does

inline HashTable table(16); // megabytes, the Hash setting changes it. Another size here changes the bench total

// the positions that some thread is searching right now
inline std::array<std::atomic<uint64_t>, 1 << 15> busy{};
constexpr int busy_depth = 3; // below this, a search is over before anyone could skip it

struct Busy {
    uint64_t key;
    std::atomic<uint64_t> &spot;

    Busy(const Board &b, const int depth) : key(b.hash + depth), spot(busy[key % busy.size()]) {}

    bool is_set() const { return spot.load(std::memory_order_relaxed) == key; }
    void set() { spot.store(key, std::memory_order_relaxed); }
    void clear() { spot.store(0, std::memory_order_relaxed); }
};

using Clock = std::chrono::steady_clock;

inline std::atomic<bool> stop_search = false; // one flag that every thread looks at. Clear it before think()

// quiet moves that were good enough to stop a search early, since they're often good in similar positions too
struct QuietMemory {
    std::array<std::array<Move, 2>, 128> killers{};               // [ply], the last two that worked there
    std::array<std::array<std::array<int, 64>, 64>, 2> history{}; // [white][from][to], how often it worked anywhere

    void remember(const Board &b, const Move m, const int depth, const int ply) {
        if (m != killers[ply][0]) {
            killers[ply][1] = killers[ply][0];
            killers[ply][0] = m;
        }
        int &value = history[b.white_to_move][m.from()][m.to()];
        const int bonus = std::min(depth * depth, 400); // deeper cutoffs save more work
        value += bonus - value * bonus / 16384;         // stays below 16384
    }

    int score(const Board &b, const Move m, const int ply) const {
        if (m == killers[ply][0]) {
            return 20001;
        }
        if (m == killers[ply][1]) {
            return 20000;
        }
        return history[b.white_to_move][m.from()][m.to()];
    }
};

// what each searching thread keeps to itself
struct Worker {
    std::vector<uint64_t> history; // the hash of every position before this one: the real game, then the moves tried
    uint64_t positions = 0;
    Clock::time_point deadline = Clock::time_point::max(); // no limit unless think() sets one
    uint64_t next_check = 0;
    bool stopped = false;
    int score = 0; // of the last move that best_move() chose
    QuietMemory quiet_memory{};

    // helpers add their positions here as they go, so that think() can report them
    std::atomic<uint64_t> *shared_positions = nullptr;
    uint64_t shared = 0; // how many of ours are in there already

    static constexpr uint64_t never = std::numeric_limits<uint64_t>::max();

    // asking the clock takes a moment, so only do it every 1000 positions
    bool should_stop() {
        if (positions >= next_check) {
            next_check = positions + 1000;
            stopped = stop_search.load(std::memory_order_relaxed) || Clock::now() >= deadline;
            share_positions();
        }
        return stopped;
    }

    void share_positions() {
        if (shared_positions != nullptr) {
            shared_positions->fetch_add(positions - shared, std::memory_order_relaxed);
            shared = positions;
        }
    }
};

constexpr bool is_capture(const Board &b, const Move m) {
    const uint64_t white_pieces =
        b.white_pawns | b.white_rooks | b.white_knights | b.white_bishops | b.white_queen | b.white_king;
    const uint64_t black_pieces =
        b.black_pawns | b.black_rooks | b.black_knights | b.black_bishops | b.black_queen | b.black_king;
    const bool is_pawn = is_set(b.white_pawns | b.black_pawns, m.from());
    return is_set(white_pieces | black_pieces, m.to()) || (is_pawn && is_set(b.en_passant, m.to()));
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

// the captures, best first: take the biggest piece, using the smallest piece
inline MoveList sorted_captures(const Board &b) {
    Move sorted[256];
    int scores[256];
    int count = 0;
    for (const Move m : generate_captures(b)) {
        const int score = 10 * piece_rank(b, m.to()) - piece_rank(b, m.from());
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

// the captures, then the quiet moves, the ones that worked before first
inline MoveList sorted_moves(const Board &b, const QuietMemory &quiet_memory, const int ply) {
    Move quiet[256];
    int scores[256];
    int count = 0;
    for (const Move m : generate_moves(b)) {
        if (is_capture(b, m)) {
            continue;
        }
        const int score = quiet_memory.score(b, m, ply);
        int i = count;
        while (i > 0 && scores[i - 1] < score) {
            quiet[i] = quiet[i - 1];
            scores[i] = scores[i - 1];
            i--;
        }
        quiet[i] = m;
        scores[i] = score;
        count++;
    }

    MoveList sorted = sorted_captures(b);
    for (int i = 0; i < count; i++) {
        sorted.push_back(quiet[i]);
    }
    return sorted;
}

// the same moves, but with this one first if it's in the list
inline MoveList put_first(const MoveList &moves, const Move first) {
    MoveList sorted;
    for (const Move m : moves) {
        if (m == first) {
            sorted.push_back(m);
        }
    }
    for (const Move m : moves) {
        if (m != first) {
            sorted.push_back(m);
        }
    }
    return sorted;
}

// a mate score counts moves from the real board, but the same position can come up at another ply,
// so the table counts from the position itself
inline int score_to_table(const int score, const int ply) {
    if (score > mate - 1000) {
        return score + ply;
    }
    return score < -mate + 1000 ? score - ply : score;
}

inline int score_from_table(const int score, const int ply) { return score_to_table(score, -ply); }

// finish the trades: only captures, until nobody wants to take any more
inline int search_captures(const Board &b, Worker &me, int alpha, int beta) {
    me.positions++;
    int best = evaluate(b); // nobody has to capture, so start from the score as it stands
    if (b.white_to_move) {
        alpha = std::max(alpha, best);
    } else {
        beta = std::min(beta, best);
    }
    if (alpha >= beta) {
        return best;
    }
    for (const Move m : sorted_captures(b)) {
        Board next = b;
        make_move(next, m);
        if (king_attacked(next, b.white_to_move)) {
            continue;
        }
        const int score = search_captures(next, me, alpha, beta);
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

// a move that another thread was already on
struct Skipped {
    uint8_t index;
    uint8_t tried; // moves before it, so that every thread looks at it equally deep
};

inline int search(const Board &b, int depth, Worker &me, int alpha = -infinity, int beta = infinity,
                  int ply = 0);

// how much less deep to look at an unlikely move, after `tried` better ones
inline int less_depth(const int depth, const int tried) {
    if (depth < 3 || tried < 3) {
        return 0;
    }
    const int less = 0.75 + std::log(depth) * std::log(tried) / 2.25; // found by trial, 1 to 3 most of the time
    return std::min(less, depth - 2);
}

// the score after a move, where `next` is the board after it
inline int search_move(const Board &next, const int depth, Worker &me, const int alpha, const int beta, const int ply,
                       const int tried, const bool unlikely) {
    if (tried > 0) {
        // the best move probably came first, so only ask "is this one better?", which is quicker than its exact score
        const bool white = !next.white_to_move;
        const int low = white ? alpha : beta - 1;
        const auto better = [&](const int score) { return white ? score > alpha : score < beta; };

        const int less = unlikely ? less_depth(depth, tried) : 0;
        int score = search(next, depth - 1 - less, me, low, low + 1, ply);
        if (less > 0 && better(score)) {
            score = search(next, depth - 1, me, low, low + 1, ply); // a surprise, so look at the full depth
        }
        if (!better(score) || (white ? score >= beta : score <= alpha)) {
            return score;
        }
    }
    return search(next, depth - 1, me, alpha, beta, ply);
}

// the same board, but it's the other side's turn
inline Board pass(const Board &b) {
    Board next = b;
    next.hash ^= en_passant_hash(b) ^ black_to_move_key;
    next.en_passant = 0;
    next.white_to_move = !b.white_to_move;
    next.quiet_moves = 0; // a pass isn't a real move, so don't look for repeats across it
    return next;
}

// with only pawns left, having to move can be what loses, so passing would be too good
inline bool only_pawns(const Board &b) {
    return b.white_to_move ? !(b.white_rooks | b.white_knights | b.white_bishops | b.white_queen)
                           : !(b.black_rooks | b.black_knights | b.black_bishops | b.black_queen);
}

// the score of this board if both sides play their best for `depth` moves
// ply = how many moves this is past the position on the real board
inline int search(const Board &b, int depth, Worker &me, int alpha, int beta, int ply) {
    if (me.should_stop()) {
        return 0; // think() throws this whole depth away
    }
    if (is_draw(b, me.history)) {
        return 0;
    }
    if (depth == 0) {
        return search_captures(b, me, alpha, beta);
    }

    const std::optional<Entry> known = table.find(b.hash);
    if (known && known->depth >= depth) {
        const int score = score_from_table(known->score, ply);
        if (known->bound == Bound::exact || (known->bound == Bound::at_least && score >= beta) ||
            (known->bound == Bound::at_most && score <= alpha)) {
            return score;
        }
    }
    const Move try_first = known ? known->move : Move{}; // Move{} is a1 to a1, never a real move

    const int alpha_before = alpha;
    const int beta_before = beta;
    me.positions++;
    int best = b.white_to_move ? -infinity : infinity; // worse than any real score
    Move best_reply{};
    bool has_move = false;
    int tried = 0;
    const bool in_check = king_attacked(b, b.white_to_move);
    me.history.push_back(b.hash);

    if (beta - alpha == 1 && !in_check) {
        const auto too_good = [&](const int score) { return b.white_to_move ? score >= beta : score <= alpha; };
        const int now = evaluate(b);

        // so far ahead that the few moves left won't change it
        const int margin = 80 * depth; // most of a pawn for each move
        if (depth <= 6 && std::abs(alpha) < mate - 1000 && too_good(b.white_to_move ? now - margin : now + margin)) {
            me.history.pop_back();
            return now;
        }

        // if we could even pass and still be too far ahead, the other side won't let us get here
        if (depth >= 3 && !only_pawns(b) && too_good(now)) {
            const int score = search(pass(b), depth - 3 - depth / 4, me, alpha, beta, ply + 1);
            if (me.stopped || too_good(score)) {
                me.history.pop_back();
                return b.white_to_move ? beta : alpha;
            }
        }
    }

    const MoveList moves = put_first(sorted_moves(b, me.quiet_memory, ply), try_first);
    InplaceVector<Skipped, 256> later;
    for (size_t i = 0; i < moves.size() + later.size(); i++) {
        const bool second_time = i >= moves.size();
        const Move m = moves[second_time ? later[i - moves.size()].index : i];
        Board next = b;
        make_move(next, m);
        if (king_attacked(next, b.white_to_move)) {
            continue;
        }
        Busy mark(next, depth);
        if (depth >= busy_depth) {
            if (has_move && !second_time && mark.is_set()) { // never skip the first move: it's usually the best
                later.push_back({static_cast<uint8_t>(i), static_cast<uint8_t>(tried++)});
                continue;
            }
            mark.set();
        }
        has_move = true; // this move is legal
        const bool unlikely = !in_check && !is_capture(b, m) && m.promotion() == no_promotion &&
                              !king_attacked(next, next.white_to_move);
        const int place = second_time ? later[i - moves.size()].tried : tried++;
        const int score = search_move(next, depth, me, alpha, beta, ply + 1, place, unlikely);
        if (depth >= busy_depth) {
            mark.clear();
        }
        if (me.stopped) {
            me.history.pop_back();
            return 0;
        }
        if (b.white_to_move ? score > best : score < best) {
            best_reply = m;
        }
        if (b.white_to_move) {
            best = std::max(best, score);
            alpha = std::max(alpha, best);
        } else {
            best = std::min(best, score);
            beta = std::min(beta, best);
        }
        if (alpha >= beta) {
            if (!is_capture(b, m)) {
                me.quiet_memory.remember(b, m, depth, ply);
            }
            break;
        }
    }
    me.history.pop_back();
    if (!has_move) {
        if (!in_check) {
            return 0; // stalemate, a draw
        }
        return b.white_to_move ? -mate + ply : mate - ply; // checkmate, the sooner the better
    }

    Entry entry;
    entry.fingerprint = b.hash;
    entry.score = score_to_table(best, ply);
    entry.move = best_reply;
    entry.depth = depth;
    if (best >= beta_before) {
        entry.bound = Bound::at_least; // we stopped early, so it could be even higher
    } else if (best <= alpha_before) {
        entry.bound = Bound::at_most;
    }
    table.store(entry);
    return best;
}

// the move that leads to the best score, looking `depth` moves ahead
inline Move best_move(const Board &b, int depth, Worker &me, const Move try_first = {}) {
    int best = 0;
    int alpha = -infinity;
    int beta = infinity;
    Move chosen{};
    bool has_move = false;
    int tried = 0;
    me.history.push_back(b.hash);
    const MoveList moves = put_first(sorted_moves(b, me.quiet_memory, 0), try_first);
    InplaceVector<uint8_t, 256> later;
    for (size_t i = 0; i < moves.size() + later.size(); i++) {
        const bool second_time = i >= moves.size();
        const Move m = moves[second_time ? later[i - moves.size()] : i];
        Board next = b;
        make_move(next, m);
        if (king_attacked(next, b.white_to_move)) {
            continue;
        }
        Busy mark(next, depth);
        if (has_move && !second_time && mark.is_set()) {
            later.push_back(i);
            continue;
        }
        mark.set();
        const int score = search_move(next, depth, me, alpha, beta, 1, tried++, false);
        mark.clear();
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
    me.history.pop_back();
    me.score = best;
    return chosen;
}

constexpr std::chrono::milliseconds forever = std::chrono::hours(24 * 365);

struct Thought {
    Move move;
    int score; // above 0 = White is ahead
    int depth;
    uint64_t positions; // all threads together
    std::chrono::milliseconds time;
};

// look 1 move ahead, then 2, then 3... until the time or the depth runs out, and report after each one
inline Thought think(const Board &b, const int max_depth, const std::chrono::milliseconds time,
                     const std::vector<uint64_t> &history, const int threads,
                     const std::function<void(const Thought &)> &report = {}) {
    const Clock::time_point start = Clock::now();

    std::atomic<uint64_t> helper_positions = 0;
    Worker me{.history = history, .deadline = start + time, .next_check = Worker::never};
    Thought thought{};
    const auto finished = [&](const Move m, const int depth) {
        const auto so_far = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start);
        thought = {.move = m, .score = me.score, .depth = depth, .positions = me.positions + helper_positions, .time = so_far};
        if (report && m != Move{}) {
            report(thought);
        }
    };
    finished(best_move(b, 1, me), 1); // this one always finishes, so there's always a move to play
    me.next_check = 0;

    // the helpers do the same search, and everything they find goes into the shared table
    std::vector<std::thread> helpers;
    for (int i = 1; i < threads; i++) {
        helpers.emplace_back([&, first = thought.move] {
            Worker helper{.history = history, .shared_positions = &helper_positions};
            Move best = first;
            for (int depth = 2; depth <= max_depth && !helper.stopped; depth++) {
                best = best_move(b, depth, helper, best);
            }
            helper.share_positions();
        });
    }

    for (int depth = 2; depth <= max_depth; depth++) {
        if (Clock::now() - start > time / 2) {
            break; // the next depth takes longer than all of these together, so it probably won't finish
        }
        const Move m = best_move(b, depth, me, thought.move);
        if (me.stopped) {
            break; // half finished, so keep the move from the last whole depth
        }
        finished(m, depth);
    }

    if (time == forever) {
        stop_search.wait(false); // even if there is nothing left to search, only answer after "stop"
    }
    stop_search = true;
    for (std::thread &helper : helpers) {
        helper.join(); // wait for it to finish
    }
    thought.positions = me.positions + helper_positions;
    return thought;
}
