#ifndef PARSER_H
#define PARSER_H

#include <cstdint>
#include <vector>
#include <functional>
#include "protocol.h"

// Callback types for when a message is successfully parsed
using TradeCallback = std::function<void(const TradeMessage&)>;
using QuoteCallback = std::function<void(const QuoteMessage&)>;

class Parser {
public:
    Parser();

    // Register callbacks to handle parsed messages
    void on_trade(TradeCallback cb);
    void on_quote(QuoteCallback cb);

    // The main processing function.
    // 'data' is the raw bytes received from the socket.
    // 'len' is the number of bytes received.
    void parse(const uint8_t* data, size_t len);

    // Statistics getters
    uint64_t get_messages_parsed() const { return messages_parsed_; }
    uint64_t get_sequence_gaps() const { return sequence_gaps_; }

private:
    // Buffer for handling fragmented messages (partial reads)
    std::vector<uint8_t> leftover_buffer_;
    
    // Tracking sequence numbers for gap detection
    // We map symbol_id -> last_sequence_number
    // (Using simple array since symbol IDs are 0-100)
    uint32_t last_seq_num_[1000]; 
    bool seq_initialized_[1000];

    // Stats
    uint64_t messages_parsed_;
    uint64_t sequence_gaps_;

    // Callbacks
    TradeCallback trade_cb_;
    QuoteCallback quote_cb_;

    // Internal helper to process a single complete message
    // Returns bytes consumed
    size_t process_message(const uint8_t* ptr, size_t available_len);
};

#endif // PARSER_H