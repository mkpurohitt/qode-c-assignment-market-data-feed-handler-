#include "visualizer.h"
#include <iostream>
#include <thread>
#include <chrono>
#include <iomanip>
#include <algorithm>

// ANSI Escape Codes for terminal control
const char* CLEAR_SCREEN = "\033[2J\033[H";
const char* COLOR_GREEN = "\033[32m";
const char* COLOR_RED = "\033[31m";
const char* COLOR_RESET = "\033[0m";

Visualizer::Visualizer(LockFreeSymbolCache& cache, Parser& parser, LatencyTracker& tracker)
    : cache_(cache), parser_(parser), tracker_(tracker), running_(false) {}

void Visualizer::start() {
    running_ = true;
    std::thread([this]() { render_loop(); }).detach();
}

void Visualizer::stop() {
    running_ = false;
}

void Visualizer::render_loop() {
    while (running_) {
        print_dashboard();
        std::this_thread::sleep_for(std::chrono::milliseconds(500)); // Update every 500ms
    }
}

void Visualizer::print_dashboard() {
    // Collect snapshot of top symbols
    struct DispRow {
        uint16_t id;
        MarketState state;
    };
    std::vector<DispRow> rows;

    for(uint16_t i=0; i<100; ++i) {
        MarketState s;
        if(cache_.get_snapshot(i, s) && s.update_count > 0) {
            rows.push_back({i, s});
        }
    }

    // Sort by most active (update count)
    std::sort(rows.begin(), rows.end(), [](const DispRow& a, const DispRow& b) {
        return a.state.update_count > b.state.update_count;
    });

    // --- RENDER ---
    std::cout << CLEAR_SCREEN;
    std::cout << "=== High-Frequency Market Data Feed Handler ===\n";
    
    // Stats Header
    LatencyTracker::Stats lat = tracker_.get_stats();
    std::cout << "Parsed: " << parser_.get_messages_parsed() 
              << " | Gaps: " << parser_.get_sequence_gaps()
              << " | Latency(p99): " << lat.p99 << " ns\n";
    std::cout << std::string(80, '-') << "\n";

    // Table Header
    std::cout << std::left 
              << std::setw(8) << "Symbol" 
              << std::setw(12) << "Bid" 
              << std::setw(12) << "Ask" 
              << std::setw(12) << "LTP" 
              << std::setw(10) << "Vol" 
              << "Updates\n";
    std::cout << std::string(80, '-') << "\n";

    // Table Body (Top 20)
    int limit = std::min((int)rows.size(), 20);
    for(int i=0; i<limit; ++i) {
        const auto& r = rows[i];
        
        // Simple color logic: Green if LTP > Bid (Buying pressure), else Red
        const char* color = (r.state.last_traded_price >= r.state.best_bid) ? COLOR_GREEN : COLOR_RED;

        std::cout << std::left << std::setw(8) << r.id;
        
        std::cout << std::fixed << std::setprecision(2);
        std::cout << std::setw(12) << r.state.best_bid;
        std::cout << std::setw(12) << r.state.best_ask;
        
        std::cout << color << std::setw(12) << r.state.last_traded_price << COLOR_RESET;
        
        std::cout << std::setw(10) << r.state.last_traded_quantity;
        std::cout << r.state.update_count << "\n";
    }
    std::cout << std::flush;
}