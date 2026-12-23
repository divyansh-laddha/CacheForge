#pragma once

#include <cstddef>
#include <optional>
#include <queue>
#include <string>
#include <unordered_map>

class FifoCache {
public:
    explicit FifoCache(std::size_t capacity) : capacity_(capacity) {}

    std::optional<std::string> get(int key) const {
        const auto it = values_.find(key);
        if (it == values_.end()) {
            return std::nullopt;
        }
        return it->second;
    }

    void put(int key, const std::string& value) {
        if (capacity_ == 0) {
            return;
        }

        // Updating an existing key preserves its original position in FIFO.
        auto it = values_.find(key);
        if (it != values_.end()) {
            it->second = value;
            return;
        }

        if (values_.size() == capacity_) {
            values_.erase(order_.front());
            order_.pop();
        }

        values_.emplace(key, value);
        order_.push(key);
    }

    std::size_t size() const {
        return values_.size();
    }

    // Return a copy so the demo can print the queue without changing the cache.
    std::queue<int> insertion_order() const {
        return order_;
    }

private:
    std::size_t capacity_;
    std::unordered_map<int, std::string> values_;
    std::queue<int> order_;
};
