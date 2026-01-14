#ifndef VISUALIZER_H
#define VISUALIZER_H

#include "lock_free_cache.h"
#include "parser.h"
#include "latency_tracker.h"
#include <atomic>

class Visualizer {
public:
    Visualizer(LockFreeSymbolCache& cache, Parser& parser, LatencyTracker& tracker);
    
    // Start the display loop in a background thread
    void start();
    
    // Stop the loop
    void stop();

private:
    LockFreeSymbolCache& cache_;
    Parser& parser_;
    LatencyTracker& tracker_;
    
    std::atomic<bool> running_;

    void render_loop();
    void print_dashboard();
};

#endif // VISUALIZER_H