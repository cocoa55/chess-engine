// Teaches the network from positions that tools/selfplay.cpp saved, and writes network_weights.hpp.
//   c++ -std=c++20 -O3 -ffast-math tools/train.cpp -o train
//   ./train network_weights.hpp 20 positions1.bin positions2.bin        goes over the positions 20 times

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <functional>
#include <memory>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include "position.hpp"

constexpr int neurons = 128;
constexpr int output_sets = 8;    // separate output weights depending on how many pieces are left
constexpr int full = 181;         // a neuron that is completely on, as a whole number
constexpr int output_one = 256;   // 1.0 in the output weights, as a whole number
constexpr float scale = 250;      // hundredths of a pawn for each 1.0 that comes out
constexpr float trust_score = 0.7; // how much to learn from the search's score, the rest is from how the game ended
constexpr float learning_rate = 0.001;
constexpr int batch_size = 16384; // positions to look at before each change to the weights

// weights with fractions, so they can change a little at a time
struct Network {
    std::array<std::array<float, neurons>, 768> pieces;
    std::array<float, neurons> start;
    std::array<std::array<float, 2 * neurons>, output_sets> output;
    std::array<float, output_sets> output_start;

    float *begin() { return pieces[0].data(); }
    static constexpr size_t size() { return sizeof(Network) / sizeof(float); }
};

// what the network looks at, and what it should answer
struct Example {
    int count = 0;
    std::array<std::array<int, 32>, 2> pieces; // seen by the side to move, and by the other side
    float target;
    int set;
};

using Sums = std::array<std::array<float, neurons>, 2>;

float sigmoid(const float x) { return 1 / (1 + std::exp(-x)); }

Example read_example(const Position &p, const bool mirror) {
    Example e;
    for_each_piece(p, [&](const int piece, int square) {
        square ^= mirror ? 7 : 0; // swap left and right
        const int white = piece * 64 + square;
        const int black = (piece + 6) % 12 * 64 + (square ^ 56);
        e.pieces[0][e.count] = p.white_to_move ? white : black;
        e.pieces[1][e.count] = p.white_to_move ? black : white;
        e.count++;
    });
    e.set = (e.count - 1) * output_sets / 32;
    const float white_wins = trust_score * sigmoid(p.score / scale) + (1 - trust_score) * (p.result + 1) / 2;
    e.target = p.white_to_move ? white_wins : 1 - white_wins;
    return e;
}

float on(const float sum) { return std::clamp(sum, 0.0f, 1.0f); }

float forward(const Network &net, const Example &e, Sums &sums) {
    float answer = net.output_start[e.set];
    for (int side = 0; side < 2; side++) {
        sums[side] = net.start;
        for (int i = 0; i < e.count; i++) {
            for (int n = 0; n < neurons; n++) {
                sums[side][n] += net.pieces[e.pieces[side][i]][n];
            }
        }
        for (int n = 0; n < neurons; n++) {
            answer += on(sums[side][n]) * on(sums[side][n]) * net.output[e.set][side * neurons + n];
        }
    }
    return answer;
}

// Adds to `slope`, for each weight, how much the mistake grows when that weight grows. Returns the mistake.
float backward(const Network &net, const Example &e, Network &slope) {
    Sums sums;
    const float chance = sigmoid(forward(net, e, sums)); // of winning
    const float mistake = chance - e.target;
    const float outer = 2 * mistake * chance * (1 - chance);
    slope.output_start[e.set] += outer;
    for (int side = 0; side < 2; side++) {
        std::array<float, neurons> inner;
        for (int n = 0; n < neurons; n++) {
            const float x = sums[side][n];
            slope.output[e.set][side * neurons + n] += outer * on(x) * on(x);
            const float steepness = x > 0 && x < 1 ? 2 * x : 0;
            inner[n] = outer * steepness * net.output[e.set][side * neurons + n];
            slope.start[n] += inner[n];
        }
        for (int i = 0; i < e.count; i++) {
            for (int n = 0; n < neurons; n++) {
                slope.pieces[e.pieces[side][i]][n] += inner[n];
            }
        }
    }
    return mistake * mistake;
}

const int thread_count = std::max(1u, std::thread::hardware_concurrency());

void on_every_thread(const std::function<void(int)> &work) {
    std::vector<std::thread> threads;
    for (int t = 0; t < thread_count; t++) {
        threads.emplace_back(work, t);
    }
    for (std::thread &t : threads) {
        t.join();
    }
}

std::vector<Position> read_positions(const std::string &name) {
    std::ifstream file(name, std::ios::binary | std::ios::ate);
    std::vector<Position> positions(file.tellg() / sizeof(Position));
    file.seekg(0);
    file.read(reinterpret_cast<char *>(positions.data()), positions.size() * sizeof(Position));
    return positions;
}

void write_weights(const Network &net, const std::string &name) {
    std::ofstream file(name);
    const auto write_list = [&](const float *values, const int count, const float one) {
        file << '{';
        for (int i = 0; i < count; i++) {
            file << std::lround(values[i] * one) << (i + 1 < count ? "," : "");
        }
        file << '}';
    };
    file << "#pragma once\n\n#include <cstdint>\n\n// written by tools/train.cpp\n\n"
         << "constexpr int neurons = " << neurons << ";\n"
         << "constexpr int output_sets = " << output_sets << ";  // which one depends on how many pieces are left\n"
         << "constexpr int full = " << full << ";       // a neuron that is completely on\n"
         << "constexpr int output_one = " << output_one << "; // 1.0 in output_weights\n"
         << "constexpr int output_scale = " << scale << ";\n\n"
         << "// [piece * 64 + square][neuron]\nalignas(64) inline constexpr int16_t piece_weights[768][neurons] = {\n";
    for (const auto &weights : net.pieces) {
        write_list(weights.data(), neurons, full);
        file << ",\n";
    }
    file << "};\n\nalignas(64) inline constexpr int16_t start_values[neurons] = ";
    write_list(net.start.data(), neurons, full);
    file << ";\n\n// [set][the side to move, the other side][neuron]\n"
         << "alignas(64) inline constexpr int16_t output_weights[output_sets][2][neurons] = {\n";
    for (const auto &weights : net.output) {
        file << '{';
        write_list(weights.data(), neurons, output_one);
        file << ",\n";
        write_list(weights.data() + neurons, neurons, output_one);
        file << "},\n";
    }
    file << "};\n\ninline constexpr int output_start[output_sets] = ";
    write_list(net.output_start.data(), output_sets, full * output_one);
    file << ";\n";
}

int main(const int argc, char **argv) {
    if (argc < 4) {
        std::printf("./train <weights file to write> <times over the positions> <positions>...\n");
        return 1;
    }
    std::vector<Position> learn, check;
    for (int i = 3; i < argc; i++) {
        for (const Position &p : read_positions(argv[i])) {
            // keep some whole games apart, to check it on games it hasn't seen
            (p.game % 64 == 0 ? check : learn).push_back(p);
        }
    }
    std::mt19937_64 random(1);
    std::shuffle(learn.begin(), learn.end(), random);
    std::printf("%zu positions, %zu more to check on\n", learn.size(), check.size());

    const auto net = std::make_unique<Network>();
    std::normal_distribution<float> spread(0, 0.05);
    std::generate(net->begin(), net->begin() + net->size(), [&] { return spread(random); });
    for (float &value : net->start) {
        value += 0.2; // most neurons start a little bit on, or they'd have nothing to learn from
    }

    // Adam: a running average of each weight's slope, and of its square, decide how far to move it
    const auto average = std::make_unique<Network>();
    const auto average_square = std::make_unique<Network>();
    std::vector<std::unique_ptr<Network>> slopes;
    for (int t = 0; t < thread_count; t++) {
        slopes.push_back(std::make_unique<Network>());
    }

    const size_t batches = learn.size() / batch_size;
    if (batches == 0) {
        std::printf("not enough positions, it needs at least %d\n", batch_size);
        return 1;
    }
    const size_t steps = batches * std::stoi(argv[2]);
    double mistakes = 0;
    for (size_t step = 0; step < steps; step++) {
        const Position *batch = learn.data() + step % batches * batch_size;
        const uint64_t coins = random();
        std::vector<double> mistakes_by_thread(thread_count);
        on_every_thread([&](const int t) {
            Network &slope = *slopes[t];
            std::fill(slope.begin(), slope.begin() + slope.size(), 0.0f);
            for (int i = t; i < batch_size; i += thread_count) {
                // the mirrored position is just as good, as long as nobody can castle
                const bool mirror = !batch[i].can_castle && (coins >> i % 61 & 1);
                mistakes_by_thread[t] += backward(*net, read_example(batch[i], mirror), slope);
            }
        });

        const float done = float(step) / steps;
        const float rate = learning_rate * (0.01 + 0.99 * (1 + std::cos(done * M_PI)) / 2); // smaller and smaller
        const float fix = 1 - std::pow(0.9, step + 1); // both averages start at 0, which is too low
        const float fix_square = 1 - std::pow(0.999, step + 1);
        on_every_thread([&](const int t) {
            for (size_t i = t * net->size() / thread_count; i < (t + 1) * net->size() / thread_count; i++) {
                float slope = 0;
                for (const auto &s : slopes) {
                    slope += s->begin()[i] / batch_size;
                }
                float &a = average->begin()[i];
                float &square = average_square->begin()[i];
                a = 0.9f * a + 0.1f * slope;
                square = 0.999f * square + 0.001f * slope * slope;
                float &weight = net->begin()[i];
                weight -= rate * (a / fix) / (std::sqrt(square / fix_square) + 1e-8f);
                weight = std::clamp(weight, -1.98f, 1.98f); // so the whole numbers stay small enough
            }
        });

        for (const double m : mistakes_by_thread) {
            mistakes += m;
        }
        if ((step + 1) % batches == 0) {
            double check_mistakes = 0;
            for (const Position &p : check) {
                Sums sums;
                const Example e = read_example(p, false);
                check_mistakes += std::pow(sigmoid(forward(*net, e, sums)) - e.target, 2);
            }
            std::printf("time %zu: average mistake %.6f, on new games %.6f\n", (step + 1) / batches,
                        mistakes / (batches * batch_size), check_mistakes / check.size());
            std::fflush(stdout);
            mistakes = 0;
        }
    }
    write_weights(*net, argv[1]);
}
