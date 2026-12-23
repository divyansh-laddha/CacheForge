#include "fifo_cache.hpp"
#include "lru_cache.hpp"
#include <iostream>
#include <stdexcept>
#include <string>

constexpr int capacity = 10'000;
constexpr int hot = 1'000;
constexpr int batches = 100;

template<class Cache>
void run(const char* name, bool refresh_on_read) {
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

    for (int batch = 0; batch < batches; ++batch) {
        const int base = batch * (capacity + hot);
        // Fill with fresh keys, then revisit the oldest 10%.
        for (int i = 0; i < capacity; ++i) request(base + i, false);
        for (int i = 0; i < hot; ++i) request(base + i, true);
        // New keys displace those revisited keys only under FIFO.
        for (int i = 0; i < hot; ++i) request(base + capacity + i, false);
        for (int i = 0; i < hot; ++i) request(base + i, refresh_on_read);
        if (cache.size() != capacity) throw std::runtime_error("Unexpected size");
    }
    std::cout << name << " passed | requests " << requests << " | hits " << hits
              << " | misses " << requests - hits << " | entries " << cache.size() << '\n';
}

int main() {
    run<FifoCache>("FIFO", false);
    run<LruCache>("LRU", true);
}
