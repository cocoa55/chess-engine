#pragma once

#include <algorithm>
#include <cctype>
#include <chrono>
#include <iostream>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "board.hpp"
#include "moves.hpp"
#include "search.hpp"

// UCI is how chess apps talk to engines: they send lines of text, and we print lines back.
// std::endl matters here, because it sends each reply right away instead of holding on to it.
// One thread reads the lines and another one searches, so "stop" gets through during a search.

constexpr int max_depth = 64;
constexpr int default_time = 1000; // for a "go" that doesn't say how long, in milliseconds
constexpr int spare_time = 20;     // for sending the move back

// 12 -> "e2"
inline std::string square_name(const int square) {
    return {static_cast<char>('a' + square % 8), static_cast<char>('1' + square / 8)};
}

// "e2e4", or "a7a8q" for a promotion
inline std::string move_name(const Move m) {
    std::string name = square_name(m.from()) + square_name(m.to());
    if (m.promotion() != 0) {
        name += " qrbn"[m.promotion()];
    }
    return name;
}

// FEN is a position written as one line of text, like "8/8/8/4k3/8/8/4P3/4K3 w - -"
inline Board board_from_fen(const std::string &fen) {
    std::istringstream in(fen);
    std::string pieces, turn, castling, en_passant;
    Board b;
    in >> pieces >> turn >> castling >> en_passant >> b.quiet_moves; // 0 if the FEN stops early

    int row = 7;
    int column = 0;
    for (const char c : pieces) {
        if (c == '/') { // next row down
            row--;
            column = 0;
        } else if (std::isdigit(c)) { // that many empty squares
            column += c - '0';
        } else {
            const uint64_t square = set_bit(0, row * 8 + column);
            switch (c) {
            case 'P': b.white_pawns |= square; break;
            case 'R': b.white_rooks |= square; break;
            case 'N': b.white_knights |= square; break;
            case 'B': b.white_bishops |= square; break;
            case 'Q': b.white_queen |= square; break;
            case 'K': b.white_king |= square; break;
            case 'p': b.black_pawns |= square; break;
            case 'r': b.black_rooks |= square; break;
            case 'n': b.black_knights |= square; break;
            case 'b': b.black_bishops |= square; break;
            case 'q': b.black_queen |= square; break;
            case 'k': b.black_king |= square; break;
            }
            column++;
        }
    }

    b.white_to_move = turn == "w";
    for (const char c : castling) { // each letter means that king and rook haven't moved
        switch (c) {
        case 'K': b.unmoved |= set_bit(0, 4) | set_bit(0, 7); break;
        case 'Q': b.unmoved |= set_bit(0, 4) | set_bit(0, 0); break;
        case 'k': b.unmoved |= set_bit(0, 60) | set_bit(0, 63); break;
        case 'q': b.unmoved |= set_bit(0, 60) | set_bit(0, 56); break;
        }
    }
    if (en_passant.size() == 2) { // "e3", or "-" for none
        b.en_passant = set_bit(0, (en_passant[1] - '1') * 8 + (en_passant[0] - 'a'));
    }
    b.hash = compute_hash(b);
    b.score = compute_score(b);
    b.pieces_left = compute_pieces_left(b);
    return b;
}

inline bool is_legal(const Board &b, const Move wanted) {
    for (const Move m : generate_moves(b)) {
        if (m == wanted) {
            Board next = b;
            make_move(next, m);
            return !king_attacked(next, b.white_to_move);
        }
    }
    return false;
}

// "position startpos moves e2e4 e7e5" or "position fen <fen> moves ..."
// history gets the hash of every position before the last one
inline Board read_position(std::istringstream &in, std::vector<uint64_t> &history) {
    history.clear();
    std::string word;
    in >> word;

    Board b = starting_board();
    if (word == "fen") {
        std::string fen;
        while (in >> word && word != "moves") {
            fen += word + ' ';
        }
        b = board_from_fen(fen);
    } else {
        in >> word; // skip "moves"
    }

    while (in >> word) { // play every move so far
        for (const Move m : generate_moves(b)) {
            if (move_name(m) == word && is_legal(b, m)) {
                history.push_back(b.hash);
                make_move(b, m);
                break;
            }
        }
    }
    return b;
}

// both threads print, and this keeps their lines whole
inline void say(const std::string &line) {
    static std::mutex printing;
    const std::lock_guard lock(printing);
    std::cout << line << std::endl;
}

// "cp 35" = 35 hundredths of a pawn ahead, "mate 3" = checkmate in 3 moves, both for the side to move
inline std::string score_name(const Board &b, const int score) {
    const int mine = b.white_to_move ? score : -score;
    if (std::abs(mine) > mate - 1000) {
        const int moves = (mate - std::abs(mine) + 1) / 2;
        return "mate " + std::to_string(mine > 0 ? moves : -moves);
    }
    return "cp " + std::to_string(mine);
}

// the moves we expect from here, as far as the table still has them
inline std::string expected_moves(Board b, Move m, const int depth, std::vector<uint64_t> history) {
    std::string names;
    for (int i = 0; i < depth; i++) {
        names += ' ' + move_name(m);
        history.push_back(b.hash);
        make_move(b, m);
        const std::optional<Entry> known = table.find(b.hash);
        if (is_draw(b, history) || !known || known->bound != Bound::exact || !is_legal(b, known->move)) {
            break;
        }
        m = known->move;
    }
    return names;
}

// "info depth 8 score cp 35 nodes 120000 nps 6000000 time 20 pv e2e4 e7e5", for the app to show
inline void say_thought(const Board &b, const std::vector<uint64_t> &history, const Thought &t) {
    const int64_t ms = t.time.count();
    say("info depth " + std::to_string(t.depth) + " score " + score_name(b, t.score) + " nodes " +
        std::to_string(t.positions) + " nps " + std::to_string(t.positions * 1000 / std::max<int64_t>(ms, 1)) +
        " time " + std::to_string(ms) + " pv" + expected_moves(b, t.move, t.depth, history));
}

// "go wtime 60000 btime 60000 winc 1000 binc 1000", "go movetime 500" or "go depth 6"
inline Move go(std::istringstream &in, const Board &b, const std::vector<uint64_t> &history, const int threads) {
    std::optional<int> time_left; // can be 0 or less when the app is slow to pass our move on
    int bonus = 0; // added to the clock after every move
    int moves_to_go = 30;
    int move_time = 0;
    int depth = 0;
    const auto report = [&](const Thought &t) { say_thought(b, history, t); };
    std::string word;
    while (in >> word) {
        if (word == (b.white_to_move ? "wtime" : "btime")) {
            in >> time_left.emplace();
        } else if (word == (b.white_to_move ? "winc" : "binc")) {
            in >> bonus;
        } else if (word == "movestogo") {
            in >> moves_to_go;
        } else if (word == "movetime") {
            in >> move_time;
        } else if (word == "depth") {
            in >> depth;
        } else if (word == "infinite") {
            return think(b, max_depth, forever, history, threads, report).move;
        }
    }

    int time = default_time;
    if (move_time > 0) {
        time = move_time - spare_time;
    } else if (time_left) {
        time = std::min(*time_left / std::max(moves_to_go, 1) + bonus * 3 / 4, *time_left / 2 - spare_time);
    } else if (depth > 0) {
        return think(b, std::min(depth, max_depth), std::chrono::hours(24), history, threads, report).move;
    }
    return think(b, depth > 0 ? std::min(depth, max_depth) : max_depth,
                 std::chrono::milliseconds(std::max(time, 1)), history, threads, report).move;
}

inline void uci_loop() {
    std::thread searcher;
    const auto wait = [&] {
        if (searcher.joinable()) {
            searcher.join(); // it has answered once this returns
        }
    };
    const auto stop = [&] {
        stop_search = true;
        stop_search.notify_all();
        wait();
    };

    Board b = starting_board();
    std::vector<uint64_t> history;
    int threads = 1;
    bool no_limit = false;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        std::string command;
        in >> command;

        if (command == "uci") {
            say("id name chess-engine\nid author robbie\n"
                "option name Threads type spin default 1 min 1 max 256\n"
                "option name Hash type spin default 16 min 1 max 4096\nuciok");
        } else if (command == "isready") {
            say("readyok");
        } else if (command == "ucinewgame") {
            stop();
            b = starting_board();
            history.clear();
            table.clear();
        } else if (command == "setoption") { // "setoption name Threads value 4"
            stop();
            std::string word, name;
            int value = 1;
            in >> word >> name >> word >> value;
            if (name == "Threads") {
                threads = std::clamp(value, 1, 256);
            } else if (name == "Hash") { // in megabytes
                table.resize(std::clamp(value, 1, 4096));
            }
        } else if (command == "position") {
            b = read_position(in, history);
        } else if (command == "go") {
            stop();
            stop_search = false; // here and not in the new thread, or it could wipe out a "stop" that comes right after
            no_limit = line.find("infinite") != std::string::npos;
            searcher = std::thread([line, b, history, threads] {
                std::istringstream words(line);
                const Move m = go(words, b, history, threads);
                const bool no_moves = m.from() == m.to(); // checkmate or stalemate
                say("bestmove " + (no_moves ? "0000" : move_name(m)));
            });
        } else if (command == "stop") {
            stop();
        } else if (command == "quit") {
            stop();
            return;
        }
    }
    if (no_limit) { // the app is gone, so nobody will say "stop"
        stop();
    }
    wait();
}
