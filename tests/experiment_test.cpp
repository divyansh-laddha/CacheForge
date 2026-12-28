#include "benchmark.hpp"
#include "shared_cache.hpp"
#include <cassert>
#include <iostream>
#include <thread>

// Exhaustively try every possible victim for short traces.
std::size_t best(const Trace& trace, std::size_t i, Trace keys, std::size_t cap) {
    if (i == trace.size() || cap == 0) return 0;
    if (std::find(keys.begin(), keys.end(), trace[i]) != keys.end())
        return 1 + best(trace, i+1, keys, cap);
    if (keys.size() < cap) {
        keys.push_back(trace[i]);
        return best(trace, i+1, keys, cap);
    }
    std::size_t result = 0;
    for (auto& key : keys) {
        int old = key;
        key = trace[i];
        result = std::max(result, best(trace, i+1, keys, cap));
        key = old;
    }
    return result;
}

template<class Cache>
void check_shared() {
    SharedCache<Cache> cache(128);
    auto task = [&](int id) {
        for (int i = 0; i < 1000; ++i) {
            const int key = 32 * id + i % 32;
            cache.put(key, std::to_string(i));
            assert(cache.get(key) == std::to_string(i));
            cache.access(i % 32, "x");
        }
    };
    std::vector<std::thread> threads;
    for (int id = 0; id < 4; ++id) threads.emplace_back(task, id);
    for (auto& t : threads) t.join();
    assert(cache.size() == 128);
}

int main() {
    const Trace anomaly{1,2,3,4,1,2,5,1,2,3,4,5};
    assert(count_hits<FifoCache>(anomaly,3) == 3);
    assert(count_hits<FifoCache>(anomaly,4) == 2);
    assert(optimal_hits(anomaly,3) == 5);
    assert(optimal_hits({},1) == 0);
    for (int code = 0; code < 2187; ++code) {
        Trace trace(7);
        int value = code;
        for (auto& key : trace) { key = value % 3; value /= 3; }
        for (unsigned cap = 0; cap <= 3; ++cap) {
            const auto limit = best(trace,0,{},cap);
            assert(optimal_hits(trace,cap) == limit);
            assert(count_hits<FifoCache>(trace,cap) <= limit);
            assert(count_hits<LruCache>(trace,cap) <= limit);
            assert(count_hits<LfuCache>(trace,cap) <= limit);
            assert(count_hits<AgedLfuCache>(trace,cap) <= limit);
        }
    }
    LfuCache aged(2, ExpiryQueue::Clock::now, 4);
    aged.put(1, "A");
    aged.get(1);
    aged.get(1);
    aged.put(2, "B"); // Counts 3 and 1 merge into 1. A is older.
    aged.put(3, "C");
    assert(!aged.get(1));
    for (auto workload : {"uniform", "hotspot", "shifting", "scan"}) {
        auto trace = generate(workload, 5000, 42);
        assert(trace == generate(workload, 5000, 42));
        const auto result = measure<LruCache>(trace, 32, 1);
        assert(result.hits == count_hits<LruCache>(trace,32));
        assert(result.evictions + result.hits + 32 == trace.size());
    }
    check_shared<FifoCache>();
    check_shared<LruCache>();
    check_shared<LfuCache>();
    check_shared<AgedLfuCache>();
    std::cout << "Offline optimum, aging, workloads and shared caches passed\n";
}
