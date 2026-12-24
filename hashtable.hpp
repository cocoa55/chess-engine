#pragma once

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
    int16_t move{};
    uint8_t depth{};
    Bound bound = Bound::exact;
};

static_assert(sizeof(Entry) == 16);

// from: 6 bits, to: 6 bits, promotion: 3 bits
constexpr char promotion_letters[] = {0, 'q', 'r', 'b', 'n'};

constexpr uint16_t pack_move(const Move m) {
    int promotion = 0;
    while (promotion_letters[promotion] != m.promotion) {
        promotion++;
    }
    return m.from | (m.to << 6) | (promotion << 12);
}

constexpr Move unpack_move(const uint16_t packed) {
    return {.from = packed & 63, .to = (packed >> 6) & 63, .promotion = promotion_letters[packed >> 12]};
}

struct HashTable
{
    std::vector<Entry> entries;

    // count has to be a power of two, like 1 << 20
    explicit HashTable(const size_t count) : entries(count) {}

    size_t slot(const uint64_t fingerprint) const {
        return fingerprint & (entries.size() - 1);
    }

    // the entry for this position, or nullptr if we don't have it
    const Entry *find(const uint64_t fingerprint) const {
        const Entry &entry = entries[slot(fingerprint)];
        return entry.fingerprint == fingerprint ? &entry : nullptr;
    }

    void store(const Entry &entry) {
        entries[slot(entry.fingerprint)] = entry;
    }
};