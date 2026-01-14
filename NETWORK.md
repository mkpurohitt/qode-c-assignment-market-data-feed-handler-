# Network Implementation Details

## Server-Side Design
* **Epoll Strategy:** We use `epoll` in default mode for the listening socket and **Edge-Triggered (EPOLLET)** mode for client sockets.
* **Broadcast:** We iterate through a map of connected file descriptors. If a client's send buffer is full (`EAGAIN`), we treat them as a "slow consumer" and disconnect them to preserve latency for other clients.
* **Protocol:** A custom binary protocol with a fixed 16-byte header and variable payloads (Trade/Quote).

## Client-Side Design
* **Socket Options:**
    * [cite_start]`TCP_NODELAY`: Disabled Nagle's algorithm to send small packets immediately[cite: 95].
    * [cite_start]`SO_RCVBUF`: Increased to 4MB to prevent kernel buffer overflows during traffic bursts[cite: 96].
* **Stream Handling:**
    TCP is a stream protocol, not packet-based. We handle two edge cases:
    1.  **Fragmentation:** A message arrives split across two `recv` calls. We buffer the partial data until the rest arrives.
    2.  **Coalescing:** Multiple messages arrive in a single `recv`. We run a loop to process them sequentially.