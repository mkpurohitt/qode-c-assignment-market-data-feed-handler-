# High-Performance Market Data Feed Handler

This project implements a low-latency market data system consisting of an Exchange Simulator (TCP Server) and a Feed Handler (TCP Client), designed for the NSE Co-location environment.

## Overview
* [cite_start]**Exchange Simulator:** Generates synthetic market ticks using Geometric Brownian Motion (GBM)[cite: 8].
* [cite_start]**Feed Handler:** Parses binary data, detects sequence gaps, and maintains a lock-free symbol cache[cite: 9].
* [cite_start]**Visualization:** Real-time terminal dashboard with latency statistics[cite: 10].

## Build & Run
**Requirements:** Linux (WSL recommended on Windows), CMake, G++.

```bash
mkdir build && cd build
cmake ..
make

# Terminal 1: Start Server
./exchange_server

# Terminal 2: Start Client
./feed_handler