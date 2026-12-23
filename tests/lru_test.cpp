#include "lru_cache.hpp"
#include <cassert>
#include <iostream>

int main() {
    LruCache cache(3);
    cache.put(1, "Apple");
    cache.put(2, "Samsung");
    cache.put(3, "Google");
    assert(cache.get(2) == "Samsung");
    assert(!cache.get(99));
    cache.put(4, "OnePlus");
    assert(!cache.get(1));
    assert(cache.size() == 3);
    assert(cache.recency_order().front().first == 3);
    assert(cache.recency_order().back().first == 4);

    cache.put(3, "Updated");
    cache.put(5, "New");
    assert(!cache.get(2));
    assert(cache.get(3) == "Updated");
    assert(cache.get(3) == "Updated");
    assert(cache.get(4) == "OnePlus");
    assert(cache.size() == 3);

    LruCache small(2);
    small.put(1, "A");
    small.put(2, "B");
    assert(small.get(1) == "A");
    small.put(3, "C");
    assert(!small.get(2));
    assert(small.get(1) == "A");

    LruCache disabled(0);
    disabled.put(1, "ignored");
    assert(!disabled.get(1));
    std::cout << "LRU tests passed\n";
}
