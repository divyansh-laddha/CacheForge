#pragma once
#include "expiry_queue.hpp"
#include <cstdint>
#include <cstddef>
#include <list>
#include <optional>
#include <string>
#include <unordered_map>

class LfuCache {
    using Keys = std::list<int>;
    struct Entry {
        std::string value;
        std::size_t frequency;
        Keys::iterator position;
        std::uint64_t last_access;
    };
    std::size_t capacity_;
    std::size_t minimum_ = 0;
    std::unordered_map<int, Entry> entries_;
    // Each frequency has its own LRU list, oldest first.
    std::unordered_map<std::size_t, Keys> buckets_;
    ExpiryQueue expiry_;
    std::size_t age_interval_;
    std::uint64_t tick_ = 0;

    void recompute_minimum() {
        minimum_ = 0;
        for (const auto& bucket : buckets_)
            if (!minimum_ || bucket.first < minimum_) minimum_ = bucket.first;
    }

    void expire(int key) {
        auto it = entries_.find(key);
        if (it == entries_.end()) return;
        const auto f = it->second.frequency;
        auto& keys = buckets_.at(f);
        keys.erase(it->second.position);
        entries_.erase(it);
        if (keys.empty()) {
            buckets_.erase(f);
            // Expiration can remove the last member of a bucket without
            // promoting it. The next nonempty frequency may be far away.
            if (minimum_ == f) recompute_minimum();
        }
    }

    void record_access() {
        ++tick_;
        if (!age_interval_ || tick_ % age_interval_ != 0) return;
        // Halving counts can merge buckets. Rebuild in true recency order.
        std::vector<std::pair<std::uint64_t, int>> ordered;
        for (const auto& [key, e] : entries_) ordered.emplace_back(e.last_access, key);
        std::sort(ordered.begin(), ordered.end());
        buckets_.clear();
        for (const auto& item : ordered) {
            auto& entry = entries_.at(item.second);
            entry.frequency = std::max<std::size_t>(1, entry.frequency / 2);
            auto& keys = buckets_[entry.frequency];
            entry.position = keys.insert(keys.end(), item.second);
        }
        recompute_minimum();
    }

    void touch(Entry& entry) {
        const auto f = entry.frequency;
        auto& next = buckets_[f + 1];
        auto& current = buckets_.at(f);
        next.splice(next.end(), current, entry.position);
        ++entry.frequency;
        entry.last_access = tick_ + 1;
        if (current.empty()) {
            buckets_.erase(f);
            if (minimum_ == f) ++minimum_;
        }
    }

public:
    explicit LfuCache(std::size_t capacity, ExpiryQueue::Now now = ExpiryQueue::Clock::now,
                      std::size_t age_interval = 0)
        : capacity_(capacity), expiry_(now), age_interval_(age_interval) {}
    LfuCache(const LfuCache&) = delete;
    LfuCache& operator=(const LfuCache&) = delete;

    std::size_t size() {
        expiry_.purge([this](int k) { expire(k); });
        return entries_.size();
    }

    std::optional<std::string> get(int key) {
        expiry_.purge([this](int k) { expire(k); });
        auto it = entries_.find(key);
        if (it == entries_.end()) return std::nullopt;
        touch(it->second);
        record_access();
        return it->second.value;
    }

    void put(int key, const std::string& value, ExpiryQueue::Ttl ttl = std::nullopt) {
        if (!capacity_) return;
        if (!expiry_.prepare(key, ttl, [this](int k) { expire(k); })) return;
        auto it = entries_.find(key);
        if (it != entries_.end()) {
            it->second.value = value;
            touch(it->second);
            record_access();
            return;
        }

        if (entries_.size() == capacity_) {
            auto& victims = buckets_.at(minimum_);
            expiry_.cancel(victims.front());
            entries_.erase(victims.front());
            victims.pop_front();
            if (victims.empty()) buckets_.erase(minimum_);
        }
        auto& first = buckets_[1];
        auto pos = first.insert(first.end(), key);
        entries_.emplace(key, Entry{value, 1, pos, tick_ + 1});
        minimum_ = 1;
        record_access();
    }
};

class AgedLfuCache : public LfuCache {
public:
    explicit AgedLfuCache(std::size_t capacity, ExpiryQueue::Now now = ExpiryQueue::Clock::now)
        : LfuCache(capacity, now, 4 * capacity) {}
};
