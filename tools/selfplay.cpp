// Plays the engine against itself and saves quiet positions to learn from.
//   c++ -std=c++20 -O3 tools/selfplay.cpp -o selfplay
//   ./selfplay positions1.bin 600 1        10 minutes, random numbers starting from 1

#include <bit>
#include <chrono>
#include <cstdio>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include "../search.hpp"
#include "position.hpp"

constexpr uint64_t enough = 800;       // positions to search before settling on a move
constexpr uint64_t too_many = 4800;    // give up on a depth that needs more than this
constexpr int clearly_won = 2000;      // hundredths of a pawn

Position pack(const Board &b) {
    const uint64_t pieces[12] = {b.white_pawns,   b.white_rooks, b.white_knights, b.white_bishops,
                                 b.white_queen,   b.white_king,  b.black_pawns,   b.black_rooks,
                                 b.black_knights, b.black_bishops, b.black_queen, b.black_king};
    Position p{};
    for (const uint64_t squares : pieces) {
        p.occupied |= squares;
    }
    int i = 0;
    for (uint64_t left = p.occupied; left != 0; left &= left - 1) {
        for (int piece = 0; piece < 12; piece++) {
            if (is_set(pieces[piece], std::countr_zero(left))) {
                p.pieces[i / 2] |= piece << (i % 2 * 4);
            }
        }
        i++;
    }
    p.white_to_move = b.white_to_move;
    p.can_castle = castling_hash(b.unmoved) != 0;
    return p;
}

struct Answer {
    int score = 0;
    Move move{}; // stays empty when there is no legal move
};

Answer look(const Board &b, Worker &me) {
    me.positions = 0;
    me.next_check = Worker::never;
    me.deadline = Clock::time_point::min(); // so the first check of the clock stops the search
    Answer answer;
    for (int depth = 1; depth <= 30 && me.positions < enough; depth++) {
        const int score = search(b, depth, me);
        if (me.stopped) {
            break;
        }
        const std::optional<Entry> entry = table.find(b.hash);
        answer = {score, entry ? entry->move : Move{}};
        me.next_check = too_many;
    }
    me.stopped = false;
    return answer;
}

std::vector<Move> legal_moves(const Board &b) {
    std::vector<Move> legal;
    for (const Move m : generate_moves(b)) {
        Board next = b;
        make_move(next, m);
        if (!king_attacked(next, b.white_to_move)) {
            legal.push_back(m);
        }
    }
    return legal;
}

// adds the quiet positions of one game to `saved`
void play_game(std::mt19937_64 &random, std::vector<Position> &saved, const uint16_t game) {
    Board b = starting_board();
    Worker me;
    table.clear();
    const auto play = [&](const Move m) {
        me.history.push_back(b.hash);
        make_move(b, m);
    };

    const int random_moves = 8 + random() % 2; // so that no two games are the same
    for (int i = 0; i < random_moves; i++) {
        const std::vector<Move> moves = legal_moves(b);
        if (moves.empty()) {
            return;
        }
        play(moves[random() % moves.size()]);
    }

    const size_t first = saved.size();
    int result = 0;
    int won_for = 0;
    for (int ply = 0; ply < 400 && !is_draw(b, me.history); ply++) {
        const bool in_check = king_attacked(b, b.white_to_move);
        const auto [score, move] = look(b, me);
        if (move == Move{}) {
            result = !in_check ? 0 : b.white_to_move ? -1 : 1;
            break;
        }
        if (ply == 0 && std::abs(score) > 600) {
            return; // the random moves already decided this one
        }
        won_for = std::abs(score) > clearly_won ? won_for + 1 : 0;
        if (won_for == 6 || std::abs(score) > mate - 1000) {
            result = score > 0 ? 1 : -1;
            break;
        }
        // the network scores calm positions. In the middle of a trade, the search has to finish it first
        if (!in_check && !is_capture(b, move) && move.promotion() == no_promotion) {
            Position p = pack(b);
            p.score = score;
            p.game = game;
            saved.push_back(p);
        }
        play(move);
    }
    for (size_t i = first; i < saved.size(); i++) {
        saved[i].result = result;
    }
}

int main(const int argc, char **argv) {
    if (argc != 4) {
        std::printf("./selfplay <file> <seconds> <seed>\n");
        return 1;
    }
    std::FILE *file = std::fopen(argv[1], "wb");
    const auto end = Clock::now() + std::chrono::seconds(std::stoi(argv[2]));
    std::mt19937_64 random(std::stoull(argv[3]));
    table.slots = std::vector<Slot>(1 << 16); // these searches are short, and a small table stays in the cache

    size_t total = 0;
    uint16_t games = 0;
    while (Clock::now() < end) {
        std::vector<Position> saved;
        play_game(random, saved, games++);
        std::fwrite(saved.data(), sizeof(Position), saved.size(), file);
        total += saved.size();
    }
    std::fclose(file);
    std::printf("%zu positions\n", total);
}
