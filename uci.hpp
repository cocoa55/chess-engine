#pragma once

#include <algorithm>
#include <cctype>
#include <chrono>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "board.hpp"
#include "moves.hpp"
#include "search.hpp"

// UCI is how chess apps talk to engines: they send lines of text, and we print lines back.
// std::endl matters here, because it sends each reply right away instead of holding on to it.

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
            if (move_name(m) == word) {
                history.push_back(b.hash);
                make_move(b, m);
                break;
            }
        }
    }
    return b;
}

// "go wtime 60000 btime 60000 winc 1000 binc 1000", "go movetime 500" or "go depth 6"
inline Move go(std::istringstream &in, const Board &b, const std::vector<uint64_t> &history, const int threads) {
    int time_left = 0;
    int bonus = 0; // added to the clock after every move
    int moves_to_go = 30;
    int move_time = 0;
    int depth = 0;
    std::string word;
    while (in >> word) {
        if (word == (b.white_to_move ? "wtime" : "btime")) {
            in >> time_left;
        } else if (word == (b.white_to_move ? "winc" : "binc")) {
            in >> bonus;
        } else if (word == "movestogo") {
            in >> moves_to_go;
        } else if (word == "movetime") {
            in >> move_time;
        } else if (word == "depth") {
            in >> depth;
        }
    }

    int time = default_time;
    if (move_time > 0) {
        time = move_time - spare_time;
    } else if (time_left != 0) {
        time = std::min(time_left / std::max(moves_to_go, 1) + bonus * 3 / 4, time_left / 2 - spare_time);
    } else if (depth > 0) {
        return think(b, std::min(depth, max_depth), std::chrono::hours(24), history, threads).move;
    }
    return think(b, depth > 0 ? std::min(depth, max_depth) : max_depth,
                 std::chrono::milliseconds(std::max(time, 1)), history, threads).move;
}

inline void uci_loop() {
    Board b = starting_board();
    std::vector<uint64_t> history;
    int threads = 1;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        std::string command;
        in >> command;

        if (command == "uci") {
            std::cout << "id name chess-engine\n";
            std::cout << "id author robbie\n";
            std::cout << "option name Threads type spin default 1 min 1 max 256\n";
            std::cout << "uciok" << std::endl;
        } else if (command == "isready") {
            std::cout << "readyok" << std::endl;
        } else if (command == "ucinewgame") {
            b = starting_board();
            history.clear();
            table.clear();
        } else if (command == "setoption") { // "setoption name Threads value 4"
            std::string word, name;
            int value = 1;
            in >> word >> name >> word >> value;
            if (name == "Threads") {
                threads = std::clamp(value, 1, 256);
            }
        } else if (command == "position") {
            b = read_position(in, history);
        } else if (command == "go") {
            const Move m = go(in, b, history, threads);
            const bool no_moves = m.from() == m.to(); // checkmate or stalemate
            std::cout << "bestmove " << (no_moves ? "0000" : move_name(m)) << std::endl;
        } else if (command == "quit") {
            return;
        }
        // "stop" does nothing yet: we only read the next line once we've answered
    }
}
