#pragma once
#include <chrono>
#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>

namespace trustbank {

// Thread-safe sliding-window event counter keyed by string (IP, e-mail, ...).
// A key is "limited" once it has `maxEvents` events inside `window`.
class RateLimiter {
public:
    RateLimiter(int maxEvents, std::chrono::milliseconds window) : max_(maxEvents), window_(window) {}

    bool allowed(const std::string& key);   // would one more event be permitted? (does not count)
    void record(const std::string& key);    // count an event (e.g. a failed login)
    bool hit(const std::string& key);       // count an event only if permitted; false when limited
    void reset(const std::string& key);
    int retryAfterSeconds(const std::string& key);  // 0 when not limited

private:
    using Clock = std::chrono::steady_clock;
    void prune(std::deque<Clock::time_point>& q, Clock::time_point now) const;
    void sweep(Clock::time_point now);

    int max_;
    std::chrono::milliseconds window_;
    std::mutex mutex_;
    std::unordered_map<std::string, std::deque<Clock::time_point>> events_;
};

}  // namespace trustbank
