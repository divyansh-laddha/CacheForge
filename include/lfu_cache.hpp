#pragma once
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
    };
    std::size_t capacity_;
    std::size_t minimum_ = 0;
    std::unordered_map<int, Entry> entries_;
    // Each frequency has its own LRU list, oldest first.
    std::unordered_map<std::size_t, Keys> buckets_;

    void touch(Entry& entry) {
        const auto f = entry.frequency;
        auto& next = buckets_[f + 1];
        auto& current = buckets_.at(f);
        next.splice(next.end(), current, entry.position);
        ++entry.frequency;
        if (current.empty()) {
            buckets_.erase(f);
            if (minimum_ == f) ++minimum_;
        }
    }

public:
    explicit LfuCache(std::size_t capacity) : capacity_(capacity) {}
    LfuCache(const LfuCache&) = delete;
    LfuCache& operator=(const LfuCache&) = delete;

    std::size_t size() const { return entries_.size(); }

    std::optional<std::string> get(int key) {
        auto it = entries_.find(key);
        if (it == entries_.end()) return std::nullopt;
        touch(it->second);
        return it->second.value;
    }

    void put(int key, const std::string& value) {
        if (!capacity_) return;
        auto it = entries_.find(key);
        if (it != entries_.end()) {
            it->second.value = value;
            touch(it->second);
            return;
        }

        if (size() == capacity_) {
            auto& victims = buckets_.at(minimum_);
            entries_.erase(victims.front());
            victims.pop_front();
            if (victims.empty()) buckets_.erase(minimum_);
        }
        auto& first = buckets_[1];
        auto pos = first.insert(first.end(), key);
        entries_.emplace(key, Entry{value, 1, pos});
        minimum_ = 1;
    }
};
