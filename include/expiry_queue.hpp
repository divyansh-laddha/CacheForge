#pragma once

#include <algorithm>
#include <chrono>
#include <functional>
#include <optional>
#include <queue>
#include <unordered_map>
#include <utility>
#include <vector>

// The heap tells us which deadline comes first. The map tells us if it
// still applies after an update, removal or reinsertion of the same key.
class ExpiryQueue {
public:
    using Clock = std::chrono::steady_clock;
    using Time = Clock::time_point;
    using Now = Time (*)();
    using Ttl = std::optional<std::chrono::milliseconds>;

    explicit ExpiryQueue(Now now = Clock::now) : now_(now) {}

    template<class Erase>
    void purge(Erase erase) {
        if (empty()) return;
        const auto now = now_();
        while (auto key = pop_expired(now)) erase(*key);
    }

    // Return false when a nonpositive TTL turns the write into a deletion.
    template<class Erase>
    bool prepare(int key, Ttl ttl, Erase erase) {
        if (!ttl && empty()) return true;
        const auto now = now_();
        while (auto expired = pop_expired(now)) erase(*expired);
        if (ttl && ttl->count() > 0) {
            schedule(key, now, *ttl);
        } else {
            cancel(key);
            if (ttl) {
                erase(key);
                return false;
            }
        }
        return true;
    }

    bool empty() const { return deadlines_.empty(); }

    void schedule(int key, Time now, std::chrono::milliseconds ttl) {
        // Clamp oversized durations before converting to the clock's finer units.
        const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
            Time::max() - std::max(now, Time{}));
        const auto deadline = ttl > remaining ? Time::max() : now + ttl;
        timers_.emplace(deadline, key);
        deadlines_[key] = deadline;
        compact();
    }

    void cancel(int key) {
        if (deadlines_.erase(key)) compact();
    }

    std::optional<int> pop_expired(Time now) {
        while (!timers_.empty() && timers_.top().first <= now) {
            const auto [deadline, key] = timers_.top();
            timers_.pop();
            auto it = deadlines_.find(key);
            if (it == deadlines_.end() || it->second != deadline) continue;
            deadlines_.erase(it);
            compact();
            return key;
        }
        return std::nullopt;
    }

private:
    Now now_;
    using Timer = std::pair<Time, int>;
    using Heap = std::priority_queue<Timer, std::vector<Timer>, std::greater<Timer>>;
    Heap timers_;
    std::unordered_map<int, Time> deadlines_;

    // Repeatedly refreshing one key must not grow the heap without bound.
    void compact() {
        if (timers_.size() <= 2 * deadlines_.size() + 32) return;
        std::vector<Timer> live;
        live.reserve(deadlines_.size());
        for (const auto& [key, deadline] : deadlines_) live.emplace_back(deadline, key);
        timers_ = Heap(std::greater<Timer>{}, std::move(live));
    }
};
