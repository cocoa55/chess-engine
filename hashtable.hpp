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
    Move move{};
    uint8_t depth{};
    Bound bound = Bound::exact;
};

static_assert(sizeof(Entry) == 16);

struct HashTable
{
    std::vector<Entry> entries;

    explicit HashTable(const size_t count) : entries(count) {}

    size_t slot(const uint64_t fingerprint) const {
        return fingerprint & (entries.size() - 1);
    }

    const Entry *find(const uint64_t fingerprint) const {
        const Entry &entry = entries[slot(fingerprint)];
        return entry.fingerprint == fingerprint ? &entry : nullptr;
    }

    void store(const Entry &entry) {
        entries[slot(entry.fingerprint)] = entry;
    }
};