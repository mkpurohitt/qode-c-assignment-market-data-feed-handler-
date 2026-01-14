#include "gbm_generator.h"
#include "timestamp.h"
#include <cmath>
#include <cstring>
#include <iostream>

// FIX: Define M_PI if the compiler doesn't provide it (Standard C++ compliance)
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

GBMGenerator::GBMGenerator(size_t num_symbols) : normal_dist_(0.0, 1.0), uniform_dist_(0.0, 1.0) {
    // Seed RNG
    std::random_device rd;
    rng_.seed(rd());

    // Initialize symbols
    for (size_t i = 0; i < num_symbols; ++i) {
        SymbolState sym;
        sym.id = static_cast<uint16_t>(i);
        
        [cite_start]// Random start price 100-5000 [cite: 61]
        std::uniform_real_distribution<double> price_dist(100.0, 5000.0);
        sym.price = price_dist(rng_);

        [cite_start]// Random volatility 0.01 - 0.06 [cite: 62]
        std::uniform_real_distribution<double> vol_dist(0.01, 0.06);
        sym.volatility = vol_dist(rng_);

        [cite_start]// Random drift -0.05 to +0.05 [cite: 54]
        std::uniform_real_distribution<double> drift_dist(-0.05, 0.05);
        sym.drift = drift_dist(rng_);
        
        sym.last_seq = 0;
        symbols_.push_back(sym);
    }
}

[cite_start]// Box-Muller Transform implementation [cite: 57, 310]
double GBMGenerator::box_muller_transform() {
    double u1 = uniform_dist_(rng_);
    double u2 = uniform_dist_(rng_);
    
    // Avoid log(0)
    if (u1 < 1e-9) u1 = 1e-9;
    
    double z0 = std::sqrt(-2.0 * std::log(u1)) * std::cos(2.0 * M_PI * u2);
    return z0;
}

bool GBMGenerator::generate_tick(uint16_t symbol_id, std::vector<uint8_t>& buffer) {
    if (symbol_id >= symbols_.size()) return false;
    SymbolState& sym = symbols_[symbol_id];

    [cite_start]// 1. Calculate new price using GBM Formula: dS = mu*S*dt + sigma*S*dW [cite: 51]
    double dW = box_muller_transform() * std::sqrt(dt_); 
    double dS = (sym.drift * sym.price * dt_) + (sym.volatility * sym.price * dW);
    
    sym.price += dS;
    if (sym.price < 0.01) sym.price = 0.01; // Protect against negative prices

    sym.last_seq++;
    uint64_t now = current_time_nanos();

    [cite_start]// 2. Decide: Trade (30%) or Quote (70%) [cite: 69, 70]
    double type_roll = uniform_dist_(rng_);
    
    if (type_roll < 0.30) {
        // --- Generate TRADE ---
        TradeMessage msg;
        msg.header.msg_type = MSG_TYPE_TRADE;
        msg.header.seq_num = sym.last_seq;
        msg.header.timestamp = now;
        msg.header.symbol_id = sym.id;
        
        msg.price = sym.price;
        msg.quantity = (static_cast<uint32_t>(uniform_dist_(rng_) * 100) + 1) * 10; // 10-1000 qty

        // Serialize to buffer
        const uint8_t* ptr = reinterpret_cast<const uint8_t*>(&msg);
        buffer.assign(ptr, ptr + sizeof(TradeMessage));
    } else {
        // --- Generate QUOTE ---
        QuoteMessage msg;
        msg.header.msg_type = MSG_TYPE_QUOTE;
        msg.header.seq_num = sym.last_seq;
        msg.header.timestamp = now;
        msg.header.symbol_id = sym.id;

        [cite_start]// Calculate spread (0.05% - 0.2%) [cite: 64]
        double spread_pct = 0.0005 + (uniform_dist_(rng_) * 0.0015);
        double half_spread = (sym.price * spread_pct) / 2.0;

        msg.bid_price = sym.price - half_spread;
        msg.ask_price = sym.price + half_spread;
        
        msg.bid_qty = (static_cast<uint32_t>(uniform_dist_(rng_) * 50) + 1) * 100;
        msg.ask_qty = (static_cast<uint32_t>(uniform_dist_(rng_) * 50) + 1) * 100;

        // Serialize
        const uint8_t* ptr = reinterpret_cast<const uint8_t*>(&msg);
        buffer.assign(ptr, ptr + sizeof(QuoteMessage));
    }

    return true;
