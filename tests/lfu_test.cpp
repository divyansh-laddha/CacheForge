#include "lfu_cache.hpp"
#include <cassert>
#include <iostream>

void test_frequency_and_tie_break() {
    LfuCache cache(3);
    cache.put(1, "A");
    cache.put(2, "B");
    cache.put(3, "C");
    assert(cache.get(1) == "A");
    assert(cache.get(2) == "B");
    assert(cache.get(1) == "A");

    cache.put(4, "D");
    assert(!cache.get(3));  // C was the only key at frequency 1.
    assert(cache.get(4) == "D");
    cache.put(5, "E");
    assert(!cache.get(2));  // B and D tied at 2, but B was older.
    assert(cache.size() == 3);
    // Checking a hit changes its frequency, so check survivors last.
    assert(cache.get(1) == "A");
    assert(cache.get(4) == "D");
    assert(cache.get(5) == "E");
}

void test_update_and_frequency_over_recency() {
    LfuCache cache(2);
    cache.put(1, "old");
    cache.put(1, "updated");
    cache.put(2, "newer");
    cache.put(3, "newest");
    assert(!cache.get(2));
    assert(cache.get(1) == "updated");
    assert(cache.size() == 2);
}

void test_capacity_edges() {
    LfuCache disabled(0);
    disabled.put(1, "ignored");
    assert(!disabled.get(1));
    assert(disabled.size() == 0);

    LfuCache single(1);
    single.put(1, "");
    assert(single.get(1).has_value());
    single.put(2, "B");
    assert(!single.get(1));
    single.put(3, "C");
    assert(!single.get(2));
    assert(single.get(3) == "C");
}

int main() {
    test_frequency_and_tie_break();
    test_update_and_frequency_over_recency();
    test_capacity_edges();
    std::cout << "LFU tests passed\n";
}
