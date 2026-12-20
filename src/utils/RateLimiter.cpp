#include "utils/RateLimiter.hpp"

namespace trustbank {

void RateLimiter::prune(std::deque<Clock::time_point>& q, Clock::time_point now) const {
    while (!q.empty() && now - q.front() >= window_) q.pop_front();
}

void RateLimiter::sweep(Clock::time_point now) {
    for (auto it = events_.begin(); it != events_.end();) {
        prune(it->second, now);
        it = it->second.empty() ? events_.erase(it) : std::next(it);
    }
}

bool RateLimiter::allowed(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = events_.find(key);
    if (it == events_.end()) return true;
    prune(it->second, Clock::now());
    if (it->second.empty()) {
        events_.erase(it);
        return true;
    }
    return static_cast<int>(it->second.size()) < max_;
}

void RateLimiter::record(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto now = Clock::now();
    auto& q = events_[key];
    prune(q, now);
    q.push_back(now);
    if (events_.size() > 10000) sweep(now);
}

bool RateLimiter::hit(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto now = Clock::now();
    auto& q = events_[key];
    prune(q, now);
    if (static_cast<int>(q.size()) >= max_) return false;
    q.push_back(now);
    if (events_.size() > 10000) sweep(now);
    return true;
}

void RateLimiter::reset(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    events_.erase(key);
}

int RateLimiter::retryAfterSeconds(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = events_.find(key);
    if (it == events_.end()) return 0;
    const auto now = Clock::now();
    prune(it->second, now);
    if (static_cast<int>(it->second.size()) < max_) return 0;
    const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(it->second.front() + window_ - now);
    const int secs = static_cast<int>((left.count() + 999) / 1000);
    return secs < 1 ? 1 : secs;
}

}  // namespace trustbank
