#pragma once
#include <cstddef>
#include <set>
#include <iterator>
#include <unordered_map>
#include <utility>
#include <vector>

using Trace = std::vector<int>;

// Mandatory admission on a miss. The value is constant to isolate key reuse.
template<class Cache>
std::size_t count_hits(const Trace& trace, std::size_t capacity) {
    Cache cache(capacity);
    std::size_t hits = 0;
    for (int key : trace) {
        if (cache.get(key)) ++hits;
        else cache.put(key, "v");
    }
    return hits;
}

// Belady's offline optimum for equal-sized entries. Never used by live caches.
inline std::size_t optimal_hits(const Trace& trace, std::size_t capacity) {
    if (!capacity) return 0;
    std::vector<std::size_t> next(trace.size(), trace.size());
    std::unordered_map<int, std::size_t> last;
    for (std::size_t i = trace.size(); i > 0; ) {
        --i;
        int key = trace[i];
        auto it = last.find(key);
        if (it != last.end()) next[i] = it->second;
        last[key] = i;
    }

    // A resident key requested now has a stored next-use index of i.
    std::set<std::pair<std::size_t, int>> resident;
    std::size_t hits = 0;
    for (std::size_t i = 0; i < trace.size(); ++i) {
        if (resident.erase({i, trace[i]})) {
            ++hits;
        } else if (resident.size() == capacity) {
            resident.erase(std::prev(resident.end()));
        }
        resident.emplace(next[i], trace[i]);
    }
    return hits;
}
