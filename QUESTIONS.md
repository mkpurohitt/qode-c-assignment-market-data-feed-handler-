# Critical Thinking Questions & Answers

## Exchange Simulator (Server)
**1. How do you efficiently broadcast to multiple clients without blocking?**
We use non-blocking sockets (`O_NONBLOCK`). [cite_start]If a `send()` call would block, it returns `EAGAIN` immediately instead of waiting, allowing the server to move to the next client[cite: 74].

**2. What happens when a client's TCP send buffer fills up?**
This indicates a "Slow Consumer." In our implementation, we disconnect the client to prevent back-pressure from stalling the entire exchange. [cite_start]A more complex production system might use an intermediate ring buffer, but eventually, slow consumers must be dropped[cite: 75].

## TCP Client
**3. Why use epoll edge-triggered instead of level-triggered?**
Edge-triggered is more efficient for high-throughput loops because it notifies us only when new data arrives, reducing the number of system calls. [cite_start]However, it requires us to drain the socket completely (read until `EAGAIN`)[cite: 111].

**4. How do you detect a silent connection drop?**
TCP does not always detect physical cable breaks immediately. We rely on the `EPOLLRDHUP` event and the fact that `recv` returns 0 on a graceful close. [cite_start]For silent drops, an application-level Heartbeat (0x03) would be required (implemented in protocol)[cite: 114].

## Binary Parser
**5. What happens when you detect a sequence gap?**
We increment a `sequence_gaps` counter. In a real trading system, we would send a "Retransmission Request" (e.g., FIX `ResendRequest`) for the missing range. [cite_start]For this feed handler, we log it and continue processing the new data to maintain real-time currency[cite: 140].

## Lock-Free Cache
**6. How do you prevent readers from seeing inconsistent state?**
We use the **SeqLock** pattern. The writer increments a sequence number before and after writing. The reader checks the sequence number before and after reading. [cite_start]If the numbers don't match (or are odd), the reader retries[cite: 163].

**7. How do you handle cache line bouncing?**
We align the `MarketState` struct to 64 bytes using `alignas(64)`. [cite_start]This ensures that each symbol's data sits on its own cache line, preventing "false sharing" where updating Symbol A invalidates the cache line for Symbol B on a different core[cite: 165].