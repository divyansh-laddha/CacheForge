#include "fifo_cache.hpp"
#include <cassert>
#include <iostream>

int main() {
    FifoCache cache(3);
    assert(!cache.get(42));
    assert(cache.size() == 0);

    cache.put(1, "Apple");
    cache.put(2, "Samsung");
    cache.put(3, "OnePlus");
    assert(cache.get(1) == "Apple");
    cache.put(4, "Google");
    assert(!cache.get(1));
    assert(cache.get(2) == "Samsung");
    assert(cache.get(3) == "OnePlus");
    assert(cache.get(4) == "Google");

    cache.put(2, "Updated");
    assert(cache.size() == 3);
    assert(cache.get(2) == "Updated");
    assert(cache.insertion_order().size() == 3);
    cache.put(5, "New");
    assert(!cache.get(2));
    assert(cache.get(3) == "OnePlus");

    FifoCache single(1);
    single.put(0, "");
    assert(single.get(0).has_value());
    single.put(1, "replacement");
    assert(!single.get(0));
    assert(single.get(1) == "replacement");

    FifoCache disabled(0);
    disabled.put(1, "ignored");
    assert(disabled.size() == 0);
    assert(!disabled.get(1));
    std::cout << "FIFO tests passed\n";
}
