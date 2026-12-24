#pragma once

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <iostream>
#include <string>
#include <thread>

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
        Worker me;
        table.clear(); // or later runs would just look up the first one's answers
        const auto start = std::chrono::steady_clock::now();
        for (const char *fen : bench_positions) {
            best_move(board_from_fen(fen), bench_depth, me);
        }
        const std::chrono::duration<double> time = std::chrono::steady_clock::now() - start;

        std::cout << "run " << run << ": " << time.count() << " s" << std::endl;
        total = me.positions;
        best_seconds = run == 1 ? time.count() : std::min(best_seconds, time.count());
    }

    std::cout << "\npositions:  " << total << "  (must stay the same if you only made it faster)\n";
    std::cout << "best time:  " << best_seconds << " s\n";
    std::cout << "speed:      " << total / best_seconds / 1'000'000 << " million positions per second\n";
}

constexpr int threads_depth = 10;
constexpr int threads_runs = 3;

// ./chess threads: how much sooner do more threads get to the same depth?
inline void run_threads_bench() {
    const int all = std::max<int>(std::thread::hardware_concurrency(), 1);
    std::vector<int> counts;
    for (const int count : {1, 2, 4}) {
        if (count < all) {
            counts.push_back(count);
        }
    }
    counts.push_back(all);

    std::printf("time to look %d moves ahead in %zu positions, middle of %d runs\n\n", threads_depth,
                std::size(bench_positions), threads_runs);
    std::printf("threads   seconds           million positions per second\n");
    double one_time = 0;
    double one_speed = 0;
    for (const int count : counts) {
        std::vector<std::pair<double, double>> runs; // seconds, speed
        for (int run = 0; run < threads_runs; run++) {
            uint64_t positions = 0;
            double seconds = 0;
            for (const char *fen : bench_positions) {
                table.clear();
                stop_search = false;
                const auto start = Clock::now();
                positions += think(board_from_fen(fen), threads_depth, std::chrono::hours(1), {}, count).positions;
                seconds += std::chrono::duration<double>(Clock::now() - start).count();
            }
            runs.push_back({seconds, positions / seconds / 1'000'000});
        }
        std::sort(runs.begin(), runs.end());
        const auto [seconds, speed] = runs[threads_runs / 2];
        if (count == 1) {
            one_time = seconds;
            one_speed = speed;
        }
        std::printf("%7d   %7.2f (%.1fx)   %7.1f (%.1fx)\n", count, seconds, one_time / seconds, speed,
                    speed / one_speed);
        std::fflush(stdout);
    }
}
