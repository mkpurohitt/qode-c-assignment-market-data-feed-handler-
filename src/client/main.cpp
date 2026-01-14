#include "feed_handler.h"
#include "parser.h"
#include "lock_free_cache.h"
#include "visualizer.h"
#include "latency_tracker.h"
#include "timestamp.h"
#include <iostream>
#include <cstdlib>

int main(int argc, char* argv[]) {
    std::string host = "127.0.0.1";
    uint16_t port = 9876;

    if (argc > 1) host = argv[1];
    if (argc > 2) port = static_cast<uint16_t>(std::atoi(argv[2]));

    // 1. Initialize Components
    LockFreeSymbolCache cache(100);
    Parser parser;
    LatencyTracker tracker;
    FeedHandler feed_handler(parser);
    Visualizer visualizer(cache, parser, tracker);

    // 2. Wire up Parser Callbacks
    // When parser gets a trade/quote, it updates the cache AND records latency
    parser.on_trade([&](const TradeMessage& msg) {
        cache.update_trade(msg.header.symbol_id, msg);
        
        // Measure end-to-end latency
        uint64_t now = current_time_nanos();
        if (now > msg.header.timestamp) {
            tracker.record(now - msg.header.timestamp);
        }
    });

    parser.on_quote([&](const QuoteMessage& msg) {
        cache.update_quote(msg.header.symbol_id, msg);
    });

    // 3. Start Systems
    visualizer.start(); // Starts UI thread

    if (!feed_handler.start(host, port)) {
        std::cerr << "Failed to start feed handler" << std::endl;
        return 1;
    }

    // 4. Run Network Loop (Blocks here)
    feed_handler.run();

    return 0;
}