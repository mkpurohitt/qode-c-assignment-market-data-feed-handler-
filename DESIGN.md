---

### 2. `DESIGN.md`
*Explains your architecture choices[cite: 268].*

```markdown
# System Design Document



[Image of Client Server Architecture Diagram]


## 1. System Architecture
The system follows a Producer-Consumer model optimized for low latency.
* **Server (Exchange):** An `epoll`-based TCP server. It runs a main loop that alternates between accepting new connections and generating market ticks. It broadcasts to all connected clients using non-blocking I/O.
* **Client (Feed Handler):** A multi-threaded application:
    * **Network Thread:** Handles `epoll` events, manages the TCP stream, and pushes updates to the cache.
    * **Visualization Thread:** Periodically reads the cache to update the TUI (Terminal User Interface).

## 2. Concurrency Model
To achieve the < 50ns read latency target[cite: 161], we use a **Lock-Free Shared Memory** model.
* **Pattern:** Sequence Lock (SeqLock).
* **Implementation:** `std::atomic<uint32_t>` serves as a version counter.
    * **Writer:** Increments sequence to odd (locking), updates data, increments to even (unlocking). Uses `memory_order_release`.
    * **Reader:** Reads sequence, copies data, checks sequence again. If changed, retries. Uses `memory_order_acquire`.
* **Alignment:** The cache entries are padded to 64 bytes (`alignas(64)`) to prevent False Sharing and cache line bouncing[cite: 301].

## 3. Memory Management
* **Zero-Copy Parsing:** The `Parser` class processes incoming bytes directly from the network buffer (`read_buffer_`). It only copies data when a message is split across two TCP packets (fragmentation), using a `leftover_buffer`.
* **Object Pooling:** To avoid latency spikes from `malloc/free`, all major vectors (symbol cache, latency tracker samples) are pre-allocated at startup.