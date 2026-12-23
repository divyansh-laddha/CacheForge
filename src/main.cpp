#include "fifo_cache.hpp"
#include "lru_cache.hpp"
#include <iostream>

void show_order(const FifoCache& cache) {
    auto keys = cache.insertion_order();
    std::cout << "   [";
    while (!keys.empty()) {
        std::cout << keys.front();
        keys.pop();
        if (!keys.empty()) std::cout << ", ";
    }
    std::cout << "]\n";
}

int main() {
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
}
