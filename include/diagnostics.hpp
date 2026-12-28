#pragma once
#include "shared_cache.hpp"
#include "workloads.hpp"
#include <atomic>
#include <iostream>
#include <thread>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <psapi.h>
#else
#include <sys/resource.h>
#endif

// Whole-process high-water mark. Use a fresh process for each policy.
inline std::size_t peak_kib() {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS info{};
    if (!GetProcessMemoryInfo(GetCurrentProcess(), &info, sizeof(info)))
        throw std::runtime_error("Memory measurement unavailable");
    return info.PeakWorkingSetSize / 1024;
#else
    rusage info{};
    if (getrusage(RUSAGE_SELF, &info)) throw std::runtime_error("Memory measurement unavailable");
#ifdef __APPLE__
    return info.ru_maxrss / 1024;
#else
    return info.ru_maxrss;
#endif
#endif
}

template<class Cache>
void profile(std::size_t capacity) {
    Cache cache(capacity);
    const auto start = peak_kib();
    const std::string payload(64, 'x');
    for (std::size_t i = 0; i < capacity; ++i) cache.put(static_cast<int>(i), payload);
    std::cout << "entries=" << cache.size() << " value_bytes=64 initial_peak_KiB="
              << start << " filled_peak_KiB=" << peak_kib() << '\n';
}

template<class Cache>
void concurrent_run(const Trace& trace, std::size_t capacity, std::size_t threads) {
    SharedCache<Cache> cache(capacity);
    std::vector<std::thread> workers;
    std::vector<std::size_t> hits(threads);
    std::atomic<std::size_t> ready{0};
    std::atomic<bool> go{false};
    auto worker = [&](std::size_t id) {
        ++ready;
        while (!go.load()) std::this_thread::yield();
        std::size_t count = 0;
        for (std::size_t i = id; i < trace.size(); i += threads)
            count += cache.access(trace[i], "v");
        hits[id] = count;
    };
    try {
        for (std::size_t i = 0; i < threads; ++i) workers.emplace_back(worker, i);
    } catch (...) {
        go = true;
        for (auto& w : workers) w.join();
        throw;
    }
    while (ready != threads) std::this_thread::yield();
    const auto start = std::chrono::steady_clock::now();
    go = true;
    for (auto& w : workers) w.join();
    const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;
    std::size_t total = 0;
    for (auto n : hits) total += n;
    std::cout << "threads=" << threads << " requests=" << trace.size() << " hits=" << total
              << " entries=" << cache.size() << " requests_per_second=" << trace.size()/elapsed.count()
              << '\n';
}
