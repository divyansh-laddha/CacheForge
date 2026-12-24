#include "fifo_cache.hpp"
#include "lfu_cache.hpp"
#include "lru_cache.hpp"
#include <iostream>
#include <stdexcept>
#include <string>

constexpr int capacity = 10'000;
constexpr int hot = 1'000;
constexpr int batches = 100;
static_assert(capacity % hot == 0 && capacity >= 2 * hot);

enum class Policy { FIFO, LRU, LFU };

template<class Cache>
void run(const char* name, Policy policy) {
    Cache cache(capacity);
    int requests = 0;
    int hits = 0;
    auto request = [&](int key, bool expect_hit) {
        ++requests;
        const auto expected = std::to_string(key);
        const auto value = cache.get(key);
        if (value.has_value() != expect_hit || (value && *value != expected)) {
            throw std::runtime_error(std::string(name) + " unexpected result at request "
                                     + std::to_string(requests));
        }
        if (value) ++hits;
        else cache.put(key, expected);
        if (cache.size() > capacity) throw std::runtime_error("Capacity exceeded");
    };

    int retained = 0;
    for (int batch = 0; batch < batches; ++batch) {
        const int base = batch * (capacity + hot);
        // LFU retains each previous batch's promoted keys. Once fewer than
        // two hot groups fit, even the second revisit misses.
        const bool first_hit = retained == 0;
        const bool second_hit = policy != Policy::FIFO && capacity - retained >= 2 * hot;
        for (int i = 0; i < capacity; ++i) request(base + i, false);
        for (int i = 0; i < hot; ++i) request(base + i, first_hit);
        for (int i = 0; i < hot; ++i) request(base + capacity + i, false);
        for (int i = 0; i < hot; ++i) request(base + i, second_hit);
        if (policy == Policy::LFU && second_hit) retained += hot;
        if (cache.size() != capacity) throw std::runtime_error("Unexpected size");
    }
    std::cout << name << " passed | requests " << requests << " | hits " << hits
              << " | misses " << requests - hits << " | entries " << cache.size() << '\n';
}

int main() {
    run<FifoCache>("FIFO", Policy::FIFO);
    run<LruCache>("LRU", Policy::LRU);
    run<LfuCache>("LFU", Policy::LFU);
}
