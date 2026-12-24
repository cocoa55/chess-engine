#pragma once

#include <array>
#include <atomic>
#include <bit>
#include <cstdint>
#include <optional>
#include <vector>

#include "board.hpp"

enum class Bound : uint8_t {
    exact,
    at_least,
    at_most,
};

struct Entry {
    uint64_t fingerprint{};
    int32_t score{};
    Move move{};
    uint8_t depth{};
    Bound bound = Bound::exact;
};

static_assert(sizeof(Entry) == 16);

// one place in the table, safe for several threads without a lock
struct Slot {
    std::atomic<uint64_t> check{}; // fingerprint ^ data
    std::atomic<uint64_t> data{};  // score, move, depth and bound
};

static_assert(sizeof(Slot) == 16);
static_assert(std::atomic<uint64_t>::is_always_lock_free);

struct HashTable
{
    std::vector<Slot> slots;

    explicit HashTable(const size_t megabytes) { resize(megabytes); }

    // also empties the table. Only while no search is running
    void resize(const size_t megabytes) {
        const size_t count = megabytes * 1024 * 1024 / sizeof(Slot);
        slots = std::vector<Slot>(); // give the old memory back first
        slots = std::vector<Slot>(std::bit_floor(count)); // slot() needs a power of two
    }

    size_t slot(const uint64_t fingerprint) const {
        return fingerprint & (slots.size() - 1);
    }

    std::optional<Entry> find(const uint64_t fingerprint) const {
        const Slot &s = slots[slot(fingerprint)];
        const uint64_t data = s.data.load(std::memory_order_relaxed);
        const uint64_t check = s.check.load(std::memory_order_relaxed);
        if ((check ^ data) != fingerprint) {
            return std::nullopt; // another position, or half of two different writes
        }
        return std::bit_cast<Entry>(std::array{fingerprint, data});
    }

    void store(const Entry &entry) {
        const auto [fingerprint, data] = std::bit_cast<std::array<uint64_t, 2>>(entry);
        Slot &s = slots[slot(fingerprint)];
        s.check.store(fingerprint ^ data, std::memory_order_relaxed);
        s.data.store(data, std::memory_order_relaxed);
    }

    // only while no search is running
    void clear() {
        for (Slot &s : slots) {
            s.check.store(0, std::memory_order_relaxed);
            s.data.store(0, std::memory_order_relaxed);
        }
    }
};
