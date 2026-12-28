#include "lru_cache.hpp"
#include "fifo_cache.hpp"
#include "lfu_cache.hpp"
#include <cassert>
#include <chrono>
#include <iostream>

using namespace std::chrono_literals;

// Advance a simulated clock so boundary checks never depend on real delays.
ExpiryQueue::Time current_time{};
ExpiryQueue::Time fake_now() { return current_time; }

void test_exact_deadline() {
    LruCache cache(2, fake_now);
    cache.put(1, "A", 5s);
    current_time += 4999ms;
    assert(cache.get(1) == "A");
    current_time += 1ms;
    assert(!cache.get(1));  // A read did not extend the TTL.
    assert(cache.size() == 0);
}

void test_expire_before_eviction() {
    LruCache cache(2, fake_now);
    cache.put(1, "A", 10s);
    cache.put(2, "B", 3s);
    current_time += 3s;
    cache.put(3, "C");
    assert(cache.size() == 2);
    assert(!cache.get(2));
    assert(cache.get(1) == "A");
    assert(cache.get(3) == "C");
}

void test_overwrites_and_eviction() {
    LruCache cache(2, fake_now);
    cache.put(1, "old", 2s);
    current_time += 1s;
    cache.put(1, "updated", 5s);
    cache.put(2, "temporary", 1s);
    cache.put(2, "permanent");
    current_time += 1s;
    assert(cache.get(1) == "updated");
    assert(cache.get(2) == "permanent");
    cache.put(3, "C"); // Evict 1 and reuse the same key.
    cache.put(1, "new", 10s);
    current_time += 4s;
    assert(cache.get(1) == "new");
    current_time += 6s;
    assert(!cache.get(1));
}

void test_multiple_timers() {
    LruCache cache(3, fake_now);
    cache.put(0, "zero", 1s);
    cache.put(1, "one", 1s);
    for (int i = 0; i < 500; ++i) cache.put(2, "two", 2s + i * 1ms);
    current_time += 1s;
    assert(cache.recency_order().size() == 1);
    current_time += 1498ms;
    assert(cache.get(2) == "two");
    current_time += 1ms;
    assert(cache.size() == 0);
    cache.put(1, "A");
    cache.put(1, "expired", 0ms);
    cache.put(2, "expired", -1ms);
    assert(cache.size() == 0);
}

template<class Cache>
void check_ttl() {
    Cache cache(3, fake_now);
    cache.put(1, "A");
    cache.put(2, "B", 5s);
    cache.put(3, "C");
    cache.put(2, "B2", 10s);
    current_time += 5s;
    assert(cache.get(2) == "B2");
    current_time += 5s;
    cache.put(4, "D");
    assert(!cache.get(2));
    assert(cache.get(1) && cache.get(3) && cache.get(4));
    cache.put(1, "replace", 0s);
    assert(cache.size() == 2);
}

int main() {
    check_ttl<FifoCache>();
    check_ttl<LruCache>();
    check_ttl<LfuCache>();
    check_ttl<AgedLfuCache>();
    test_exact_deadline();
    test_expire_before_eviction();
    test_overwrites_and_eviction();
    test_multiple_timers();
    std::cout << "Expiration tests passed\n";
}
