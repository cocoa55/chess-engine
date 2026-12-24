#pragma once

#include <algorithm>
#include <chrono>
#include <iostream>
#include <string>

#include "board.hpp"
#include "search.hpp"
#include "uci.hpp"

// Changing these changes the total, so old and new numbers can't be compared any more.
constexpr int bench_depth = 6;
constexpr int bench_runs = 5;

constexpr const char *bench_positions[] = {
    "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq -",                 // start
    "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq -",     // Kiwipete, very busy
    "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - -",  // busy middlegame
    "r2q1rk1/1b2bppp/p1n1pn2/1pp5/3P4/1BN1PN2/PP2QPPP/R1BR2K1 w - -",       // quiet middlegame
    "r1bqk2r/ppp2ppp/2np1n2/2b1p3/2B1P3/2PP1N2/PP3PPP/RNBQK2R b KQkq -",    // quiet opening
    "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - -",                                // endgame
};

inline void run_bench() {
    uint64_t total = 0;
    double best_seconds = 0;

    for (int run = 1; run <= bench_runs; run++) {
        positions_searched = 0;
        table.entries.assign(table_entries, {}); // or later runs would just look up the first one's answers
        const auto start = std::chrono::steady_clock::now();
        for (const char *fen : bench_positions) {
            best_move(board_from_fen(fen), bench_depth);
        }
        const std::chrono::duration<double> time = std::chrono::steady_clock::now() - start;

        std::cout << "run " << run << ": " << time.count() << " s" << std::endl;
        total = positions_searched;
        best_seconds = run == 1 ? time.count() : std::min(best_seconds, time.count());
    }

    std::cout << "\npositions:  " << total << "  (must stay the same if you only made it faster)\n";
    std::cout << "best time:  " << best_seconds << " s\n";
    std::cout << "speed:      " << total / best_seconds / 1'000'000 << " million positions per second\n";
}
