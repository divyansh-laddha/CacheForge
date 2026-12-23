#pragma once

#include <cstddef>
#include <list>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>

class LruCache {
    using Entries = std::list<std::pair<int, std::string>>;
    std::size_t capacity_;
    Entries order_;  // Front = least recent, back = most recent.
    std::unordered_map<int, Entries::iterator> positions_;

public:
    explicit LruCache(std::size_t capacity) : capacity_(capacity) {}

    // A shallow copy would leave iterators pointing into the original list.
    LruCache(const LruCache&) = delete;
    LruCache& operator=(const LruCache&) = delete;

    std::optional<std::string> get(int key) {
        auto it = positions_.find(key);
        if (it == positions_.end()) return std::nullopt;

        auto node = it->second;
        order_.splice(order_.end(), order_, node);
        return node->second;
    }

    void put(int key, const std::string& value) {
        if (capacity_ == 0) return;

        auto it = positions_.find(key);
        if (it != positions_.end()) {
            auto node = it->second;
            node->second = value;
            order_.splice(order_.end(), order_, node);
            return;
        }

        if (order_.size() == capacity_) {
            positions_.erase(order_.front().first);
            order_.pop_front();
        }

        auto node = order_.emplace(order_.end(), key, value);
        positions_.emplace(key, node);
    }

    std::size_t size() const { return order_.size(); }
    const Entries& recency_order() const { return order_; }
};
