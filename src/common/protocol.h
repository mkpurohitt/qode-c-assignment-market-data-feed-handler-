#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <cstdint>

// Message Types [cite: 120]
constexpr uint16_t MSG_TYPE_TRADE = 0x01;
constexpr uint16_t MSG_TYPE_QUOTE = 0x02;
constexpr uint16_t MSG_TYPE_HEARTBEAT = 0x03;

// Subscription Command [cite: 101]
constexpr uint8_t CMD_SUBSCRIBE = 0xFF;

#pragma pack(push, 1) // Ensure no padding for network transmission

// Standard Header (16 bytes) [cite: 119]
struct MessageHeader {
    uint16_t msg_type;
    uint32_t seq_num;
    uint64_t timestamp; // Nanoseconds since epoch
    uint16_t symbol_id;
};

// Trade Payload (12 bytes) [cite: 124]
struct TradeMessage {
    MessageHeader header;
    double price;       // 8 bytes
    uint32_t quantity;  // 4 bytes
};

// Quote Payload (24 bytes) [cite: 125]
struct QuoteMessage {
    MessageHeader header;
    double bid_price;   // 8 bytes
    uint32_t bid_qty;   // 4 bytes
    double ask_price;   // 8 bytes
    uint32_t ask_qty;   // 4 bytes
};

// Heartbeat (Header only) [cite: 125]
struct HeartbeatMessage {
    MessageHeader header;
};

// Client Subscription Request [cite: 100-103]
struct SubscriptionRequest {
    uint8_t command;    // 0xFF
    uint16_t count;     // Number of symbols
    // uint16_t symbol_ids[] follows immediately
};

#pragma pack(pop)

#endif // PROTOCOL_H