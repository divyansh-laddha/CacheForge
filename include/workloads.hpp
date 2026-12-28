#pragma once
#include "replay.hpp"
#include <fstream>
#include <random>
#include <stdexcept>
#include <string>

inline Trace load_trace(const std::string& path) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error("Cannot open trace file");
    Trace trace;
    for (std::string token; file >> token;) {
        std::size_t end;
        int key = std::stoi(token, &end);
        if (end != token.size()) throw std::invalid_argument("Expected integer keys");
        trace.push_back(key);
        if (trace.size() > 5'000'000) throw std::length_error("Trace exceeds 5M keys");
    }
    if (trace.empty() || file.bad()) throw std::runtime_error("Empty or unreadable trace");
    return trace;
}

inline Trace generate(const std::string& name, std::size_t count, unsigned seed) {
    Trace trace;
    trace.reserve(count);
    std::mt19937 rng(seed);
    for (std::size_t i = 0; i < count; ++i) {
        const int random_key = rng() % 4096;
        const int hot_key = random_key % 128;
        if (name == "uniform") trace.push_back(random_key);
        else if (name == "hotspot")
            trace.push_back(rng() % 10 < 9 ? hot_key : random_key);
        else if (name == "shifting") {
            const int phase = static_cast<int>(8 * i / count);
            trace.push_back(rng() % 10 < 9 ? phase * 128 + hot_key : random_key);
        } else if (name == "scan")
            trace.push_back(i % 1024 < 768 ? hot_key : 4096 + static_cast<int>(i));
        else throw std::invalid_argument("Unknown workload");
    }
    return trace;
}
