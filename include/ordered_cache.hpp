#pragma once

#include "expiry_queue.hpp"
#include <cstddef>
#include <list>
#include <queue>
#include <string>
#include <unordered_map>

enum class Order { Insertion, Recency };

// Both policies evict at the front. Only LRU moves a hit to the back.
// A list lets a timer unlink an expired key even from the middle of FIFO.
template<Order policy>
class OrderedCache {
    using Entries = std::list<std::pair<int, std::string>>;
    std::size_t capacity_;
    Entries order_;
    std::unordered_map<int, Entries::iterator> positions_;
    ExpiryQueue expiry_;

    void erase_node(int key) {
        auto it = positions_.find(key);
        if (it == positions_.end()) return;
        order_.erase(it->second);
        positions_.erase(it);
    }

    void purge() {
        expiry_.purge([this](int key) { erase_node(key); });
    }

    void touch(Entries::iterator node) {
        if constexpr (policy == Order::Recency)
            order_.splice(order_.end(), order_, node);
    }

public:
    explicit OrderedCache(std::size_t capacity, ExpiryQueue::Now now = ExpiryQueue::Clock::now)
        : capacity_(capacity), expiry_(now) {}

    OrderedCache(const OrderedCache&) = delete;
    OrderedCache& operator=(const OrderedCache&) = delete;

    std::optional<std::string> get(int key) {
        purge();
        auto it = positions_.find(key);
        if (it == positions_.end()) return std::nullopt;
        auto node = it->second;
        touch(node);
        return node->second;
    }

    void put(int key, const std::string& value, ExpiryQueue::Ttl ttl = std::nullopt) {
        if (!capacity_) return;
        if (!expiry_.prepare(key, ttl, [this](int k) { erase_node(k); })) return;

        auto it = positions_.find(key);
        if (it != positions_.end()) {
            auto node = it->second;
            node->second = value;
            touch(node);
            return;
        }

        if (order_.size() == capacity_) {
            const int victim = order_.front().first;
            expiry_.cancel(victim);
            erase_node(victim);
        }
        auto node = order_.emplace(order_.end(), key, value);
        positions_.emplace(key, node);
    }

    std::size_t size() {
        purge();
        return order_.size();
    }

    const Entries& recency_order() {
        purge();
        return order_;
    }

    std::queue<int> insertion_order() {
        purge();
        std::queue<int> result;
        for (const auto& item : order_) result.push(item.first);
        return result;
    }
};
