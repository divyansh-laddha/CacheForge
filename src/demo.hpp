#pragma once
#include "fifo_cache.hpp"
#include "lfu_cache.hpp"
#include "lru_cache.hpp"
#include <iostream>

inline void show_order(FifoCache& cache) {
    auto keys = cache.insertion_order();
    std::cout << "   [";
    while (!keys.empty()) {
        std::cout << keys.front();
        keys.pop();
        if (!keys.empty()) std::cout << ", ";
    }
    std::cout << "]\n";
}

inline void demo() {
    FifoCache cache(3);
    std::cout << "CacheForge | FIFO | Capacity 3 | Oldest key on the left\n\n";
    for (int key : {1, 2, 3, 1, 4, 1, 2}) {
        std::cout << "GET " << key;
        auto value = cache.get(key);
        if (value) {
            std::cout << "   HIT    " << *value;
        } else {
            // Simulate loading the missing item from a data source.
            std::cout << "   MISS   loading item " << key;
            cache.put(key, "item " + std::to_string(key));
        }
        show_order(cache);
    }

    std::cout << "\nCacheForge | LRU | Least recent on the left\n";
    LruCache lru(3);
    lru.put(1, "Apple");
    lru.put(2, "Samsung");
    lru.put(3, "Google");
    auto print_order = [&lru]() {
        for (const auto& [key, value] : lru.recency_order()) {
            std::cout << " [" << key << ", " << value << "]";
        }
        std::cout << '\n';
    };
    std::cout << "Start  ";
    print_order();
    lru.get(2);
    std::cout << "GET 2  ";
    print_order();
    lru.put(4, "OnePlus");
    std::cout << "PUT 4  ";
    print_order();

    std::cout << "\nCacheForge | LFU | Frequency tie broken by recency\n";
    LfuCache lfu(3);
    lfu.put(1, "A");
    lfu.put(2, "B");
    lfu.put(3, "C");
    lfu.get(1);
    lfu.get(2);
    lfu.get(1);
    lfu.put(4, "D");
    lfu.get(4);
    lfu.put(5, "E");
    for (int key = 1; key <= 5; ++key)
        std::cout << "GET " << key << "   " << lfu.get(key).value_or("MISS") << '\n';

    std::cout << "\nCacheForge | TTL | Simulated clock\n";
    static ExpiryQueue::Time now{};
    now = {};
    LruCache timed(2, [] { return now; });
    timed.put(1, "Apple", std::chrono::seconds(5));
    for (int second : {0,4,5}) {
        now = ExpiryQueue::Time{} + std::chrono::seconds(second);
        std::cout << second << "s   " << timed.get(1).value_or("MISS") << '\n';
    }
}
