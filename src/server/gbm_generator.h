#ifndef GBM_GENERATOR_H
#define GBM_GENERATOR_H

#include <vector>
#include <random>
#include <cstdint>
#include "protocol.h"

struct SymbolState {
    uint16_t id;
    double price;
    double drift;       // mu
    double volatility;  // sigma
    uint32_t last_seq;
};

class GBMGenerator {
public:
    // Initialize with specific number of symbols
    GBMGenerator(size_t num_symbols = 100);

    // Calculate next price for a specific symbol using GBM
    // Returns true if a message was generated
    bool generate_tick(uint16_t symbol_id, std::vector<uint8_t>& buffer);

private:
    std::vector<SymbolState> symbols_;
    
    // Random Number Generation
    std::mt19937 rng_;
    std::normal_distribution<double> normal_dist_; // Standard normal (0,1)
    std::uniform_real_distribution<double> uniform_dist_; // For trade vs quote decision

    // Simulation Parameters
    const double dt_ = 0.001; // Time step (1ms) [cite: 56]
    
    // Helper to generate normally distributed random variable using Box-Muller
    double box_muller_transform();
};

#endif // GBM_GENERATOR_H