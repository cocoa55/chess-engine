#pragma once
#include <cassert>
#include <cstddef>

template <typename T, size_t Capacity>
    requires(Capacity > 0)
struct InplaceVector {
    void push_back(const T &item) {
        assert(Capacity > count);
        data[count] = item;
        count++;
    }

    const T *begin() const { return data; }

    const T *end() const { return data + count; }

    [[nodiscard]] size_t size() const { return count; }

  private:
    T data[Capacity];
    size_t count = 0;
};
