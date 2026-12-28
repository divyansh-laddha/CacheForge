#pragma once
#include "expiry_queue.hpp"
#include <mutex>
#include <string>

// A hit can mutate order, frequency or expiry state, so reads also lock.
template<class Cache>
class SharedCache {
    Cache cache_;
    std::mutex mutex_;
public:
    explicit SharedCache(std::size_t capacity) : cache_(capacity) {}

    std::optional<std::string> get(int key) {
        std::lock_guard<std::mutex> lock(mutex_);
        return cache_.get(key);
    }
    void put(int key, const std::string& value, ExpiryQueue::Ttl ttl = std::nullopt) {
        std::lock_guard<std::mutex> lock(mutex_);
        cache_.put(key, value, ttl);
    }
    bool access(int key, const std::string& fallback) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (cache_.get(key)) return true;
        cache_.put(key, fallback);
        return false;
    }
    std::size_t size() {
        std::lock_guard<std::mutex> lock(mutex_);
        return cache_.size();
    }
};
