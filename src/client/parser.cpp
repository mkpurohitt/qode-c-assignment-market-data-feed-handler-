#include "parser.h"
#include <cstring>
#include <iostream>

Parser::Parser() : messages_parsed_(0), sequence_gaps_(0) {
    // Initialize sequence trackers
    std::memset(last_seq_num_, 0, sizeof(last_seq_num_));
    std::memset(seq_initialized_, 0, sizeof(seq_initialized_));
}

void Parser::on_trade(TradeCallback cb) {
    trade_cb_ = cb;
}

void Parser::on_quote(QuoteCallback cb) {
    quote_cb_ = cb;
}

void Parser::parse(const uint8_t* data, size_t len) {
    // If we have leftover bytes from a previous partial message,
    // we must combine them with the new data.
    if (!leftover_buffer_.empty()) {
        leftover_buffer_.insert(leftover_buffer_.end(), data, data + len);
        
        // Process the combined buffer
        size_t consumed = 0;
        const uint8_t* buffer_ptr = leftover_buffer_.data();
        size_t buffer_len = leftover_buffer_.size();

        while (consumed < buffer_len) {
            size_t bytes_read = process_message(buffer_ptr + consumed, buffer_len - consumed);
            if (bytes_read == 0) break; // Incomplete message
            consumed += bytes_read;
        }

        // If we consumed everything, clear buffer. 
        // If not, keep the remaining bytes for next time.
        if (consumed == buffer_len) {
            leftover_buffer_.clear();
        } else {
            // Remove consumed part, keep rest
            std::vector<uint8_t> remaining(buffer_ptr + consumed, buffer_ptr + buffer_len);
            leftover_buffer_ = std::move(remaining);
        }
    } else {
        // Zero-copy path: Process directly from network buffer
        size_t consumed = 0;
        while (consumed < len) {
            size_t bytes_read = process_message(data + consumed, len - consumed);
            if (bytes_read == 0) {
                // Found an incomplete message at the end of the packet.
                // Save it to the leftover buffer.
                leftover_buffer_.assign(data + consumed, data + len);
                break;
            }
            consumed += bytes_read;
        }
    }
}

size_t Parser::process_message(const uint8_t* ptr, size_t available_len) {
    // 1. Check if we have enough bytes for at least the header
    if (available_len < sizeof(MessageHeader)) {
        return 0; // Incomplete
    }

    // cast to header to check type
    const MessageHeader* header = reinterpret_cast<const MessageHeader*>(ptr);

    // 2. Determine expected size based on type
    size_t expected_size = 0;
    if (header->msg_type == MSG_TYPE_TRADE) {
        expected_size = sizeof(TradeMessage);
    } else if (header->msg_type == MSG_TYPE_QUOTE) {
        expected_size = sizeof(QuoteMessage);
    } else if (header->msg_type == MSG_TYPE_HEARTBEAT) {
        expected_size = sizeof(HeartbeatMessage);
    } else {
        // Unknown message type? potentially corrupt stream. 
        // For this assignment, we skip 1 byte to try to resync (simple heuristic)
        return 1; 
    }

    // 3. Check if we have the full message
    if (available_len < expected_size) {
        return 0; // Incomplete
    }

    // 4. Sequence Gap Detection 
    uint16_t sym_id = header->symbol_id;
    if (sym_id < 1000) {
        if (seq_initialized_[sym_id]) {
            if (header->seq_num != last_seq_num_[sym_id] + 1) {
                sequence_gaps_++;
                // In a real system we might request retransmission here
            }
        }
        seq_initialized_[sym_id] = true;
        last_seq_num_[sym_id] = header->seq_num;
    }

    // 5. Dispatch to callbacks
    if (header->msg_type == MSG_TYPE_TRADE && trade_cb_) {
        const TradeMessage* msg = reinterpret_cast<const TradeMessage*>(ptr);
        trade_cb_(*msg);
    } else if (header->msg_type == MSG_TYPE_QUOTE && quote_cb_) {
        const QuoteMessage* msg = reinterpret_cast<const QuoteMessage*>(ptr);
        quote_cb_(*msg);
    }
    
    messages_parsed_++;
    return expected_size;
}