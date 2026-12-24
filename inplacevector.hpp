#pragma once
#include <cassert>

template <typename T, size_t Capacity>
    requires(Capacity > 0)
struct InplaceVector {
    constexpr void push_back(const T &item) {
        assert(Capacity > count);
        data[count] = item;
        count++;
    }

    constexpr const T &operator[](const size_t i) const {
        assert(i < count);
        return data[i];
    }

    constexpr const T *begin() const { return data; }

    constexpr const T *end() const { return data + count; }

    [[nodiscard]] constexpr size_t size() const { return count; }

  private:
    T data[Capacity];
    size_t count = 0;
};
