#ifndef LATENCY_TRACKER_H
#define LATENCY_TRACKER_H

#include <vector>
#include <algorithm>
#include <cmath>
#include <mutex>

class LatencyTracker {
public:
    LatencyTracker() {
        samples_.reserve(100000); // Reserve space for 100k samples
    }

    void record(uint64_t latency_ns) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (samples_.size() < 100000) {
            samples_.push_back(latency_ns);
        } else {
            // Ring buffer overwriting (simple modulo for speed)
            samples_[total_count_ % 100000] = latency_ns;
        }
        total_count_++;
    }

    struct Stats {
        uint64_t min = 0;
        uint64_t max = 0;
        uint64_t avg = 0;
        uint64_t p50 = 0;
        uint64_t p99 = 0;
        uint64_t count = 0;
    };

    Stats get_stats() {
        std::lock_guard<std::mutex> lock(mutex_);
        Stats s;
        s.count = total_count_;
        if (samples_.empty()) return s;

        // Copy samples to sort them for percentiles
        std::vector<uint64_t> sorted = samples_;
        std::sort(sorted.begin(), sorted.end());

        s.min = sorted.front();
        s.max = sorted.back();
        
        uint64_t sum = 0;
        for (auto v : sorted) sum += v;
        s.avg = sum / sorted.size();

        s.p50 = sorted[static_cast<size_t>(sorted.size() * 0.50)];
        s.p99 = sorted[static_cast<size_t>(sorted.size() * 0.99)];

        return s;
    }

private:
    std::vector<uint64_t> samples_;
    uint64_t total_count_ = 0;
    std::mutex mutex_;
};

#endif // LATENCY_TRACKER_H