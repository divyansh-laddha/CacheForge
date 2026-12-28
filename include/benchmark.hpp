#pragma once
#include "fifo_cache.hpp"
#include "lfu_cache.hpp"
#include "lru_cache.hpp"
#include "workloads.hpp"
#include <iomanip>
#include <ostream>

struct Result {
    std::size_t hits;
    std::size_t evictions;
    double mean_ns;
};

template<class Cache>
Result measure(const Trace& trace, std::size_t capacity, int repeats) {
    using Clock = std::chrono::steady_clock;
    std::vector<double> samples;
    std::size_t hits = 0;
    for (int i = 0; i < repeats; ++i) {
        Cache cache(capacity);
        hits = 0;
        const auto start = Clock::now();
        for (int key : trace) {
            if (cache.get(key)) ++hits;
            else cache.put(key, "v");
        }
        const auto elapsed = Clock::now() - start;
        samples.push_back(std::chrono::duration<double, std::nano>(elapsed).count() / trace.size());
    }
    std::sort(samples.begin(), samples.end());
    // Each miss inserts a key. Once full every additional miss evicts one.
    const auto misses = trace.size() - hits;
    return {hits, misses - std::min(misses, capacity), samples[samples.size() / 2]};
}

inline void compare(std::ostream& out, const std::string& name, const Trace& trace,
                    std::size_t capacity, unsigned seed, int repeats) {
    const auto optimum = optimal_hits(trace, capacity);
    auto row = [&](const char* policy, Result result) {
        if (result.hits > optimum) throw std::logic_error("Offline optimum exceeded");
        out << name << ',' << seed << ',' << trace.size() << ',' << capacity << ','
            << policy << ',' << result.hits << ',' << trace.size() - result.hits << ','
            << result.evictions << ',' << std::fixed << std::setprecision(4)
            << 100.0 * result.hits / trace.size() << ',' << result.mean_ns << ','
            << (result.mean_ns > 0 ? 1e9 / result.mean_ns : 0) << ',' << optimum
            << ',' << repeats << '\n';
    };
    row("FIFO", measure<FifoCache>(trace, capacity, repeats));
    row("LRU", measure<LruCache>(trace, capacity, repeats));
    row("LFU", measure<LfuCache>(trace, capacity, repeats));
    row("Aged LFU", measure<AgedLfuCache>(trace, capacity, repeats));
}
