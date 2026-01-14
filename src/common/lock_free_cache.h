#ifndef LOCK_FREE_CACHE_H
#define LOCK_FREE_CACHE_H

#include <atomic>
#include <vector>
#include <cstdint>
#include <cstring>
#include "protocol.h"

// The data structure representing the snapshot of a symbol
struct MarketState {
    double best_bid = 0.0;
    double best_ask = 0.0;
    uint32_t bid_quantity = 0;
    uint32_t ask_quantity = 0;
    double last_traded_price = 0.0;
    uint32_t last_traded_quantity = 0;
    uint64_t last_update_time = 0;
    uint64_t update_count = 0;
};

class LockFreeSymbolCache {
public:
    LockFreeSymbolCache(size_t num_symbols = 100) {
        // Resize vector to hold atomic wrappers
        entries_.resize(num_symbols);
    }

    // WRITER FUNCTION (Called by FeedHandler)
    // Uses std::memory_order_release to ensure writes are visible
    void update_trade(uint16_t symbol_id, const TradeMessage& msg) {
        if (symbol_id >= entries_.size()) return;
        
        Entry& e = entries_[symbol_id];
        
        // 1. Increment sequence (odd = writing in progress)
        uint32_t seq = e.seq.load(std::memory_order_relaxed);
        e.seq.store(seq + 1, std::memory_order_relaxed);
        
        // 2. Update Data
        // We use relaxed ordering here because the seq number acts as the fence
        e.state.last_traded_price = msg.price;
        e.state.last_traded_quantity = msg.quantity;
        e.state.last_update_time = msg.header.timestamp;
        e.state.update_count++;

        // 3. Increment sequence (even = writing done)
        // Release ensures all previous writes (step 2) are visible to other threads
        e.seq.store(seq + 2, std::memory_order_release);
    }

    void update_quote(uint16_t symbol_id, const QuoteMessage& msg) {
        if (symbol_id >= entries_.size()) return;

        Entry& e = entries_[symbol_id];

        uint32_t seq = e.seq.load(std::memory_order_relaxed);
        e.seq.store(seq + 1, std::memory_order_relaxed);

        e.state.best_bid = msg.bid_price;
        e.state.best_ask = msg.ask_price;
        e.state.bid_quantity = msg.bid_qty;
        e.state.ask_quantity = msg.ask_qty;
        e.state.last_update_time = msg.header.timestamp;
        e.state.update_count++;

        e.seq.store(seq + 2, std::memory_order_release);
    }

    // READER FUNCTION (Called by Visualizer)
    // Uses "SeqLock" pattern (Optimistic Read)
    bool get_snapshot(uint16_t symbol_id, MarketState& out_state) const {
        if (symbol_id >= entries_.size()) return false;

        const Entry& e = entries_[symbol_id];
        uint32_t seq_start, seq_end;

        // Try reading until we get a consistent snapshot
        // (If writer interrupts us, loop again)
        int retries = 0;
        do {
            // 1. Read Sequence (Acquire)
            seq_start = e.seq.load(std::memory_order_acquire);
            
            // If sequence is odd, writer is currently writing. Spin/Wait.
            if (seq_start % 2 != 0) {
                std::atomic_thread_fence(std::memory_order_acquire); // light pause
                continue;
            }

            // 2. Copy Data
            // This might be a "torn read" if writer interrupts here
            out_state = e.state;

            // 3. Read Sequence Again (Acquire)
            std::atomic_thread_fence(std::memory_order_acquire);
            seq_end = e.seq.load(std::memory_order_acquire);

            if (retries++ > 10) return false; // Avoid infinite loops in bad cases

        } while (seq_start != seq_end); // If changed, retry

        return true;
    }

private:
    // Align to cache line (64 bytes) to prevent "False Sharing" [cite: 301]
    struct alignas(64) Entry {
        std::atomic<uint32_t> seq{0}; // Version counter
        MarketState state;
    };

    std::vector<Entry> entries_;
};

#endif // LOCK_FREE_CACHE_H