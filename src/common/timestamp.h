#ifndef TIMESTAMP_H
#define TIMESTAMP_H

#include <chrono>
#include <cstdint>

inline uint64_t current_time_nanos() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
}

#endif // TIMESTAMP_H