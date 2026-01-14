#include "exchange_server.h"
#include <iostream>
#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <cstring>
#include <thread>
#include <chrono>

#define MAX_EVENTS 64

ExchangeServer::ExchangeServer(uint16_t port, size_t num_symbols)
    : port_(port), server_fd_(-1), epoll_fd_(-1), gbm_(num_symbols), target_tick_rate_(10000) {}

ExchangeServer::~ExchangeServer() {
    if (server_fd_ != -1) close(server_fd_);
    if (epoll_fd_ != -1) close(epoll_fd_);
}

void ExchangeServer::set_nonblocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

bool ExchangeServer::init() {
    // 1. Create Server Socket
    server_fd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd_ < 0) {
        perror("socket");
        return false;
    }

    // 2. Set Socket Options (Reuse Addr)
    int opt = 1;
    setsockopt(server_fd_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    set_nonblocking(server_fd_);

    // 3. Bind
    struct sockaddr_in address;
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(port_);

    if (bind(server_fd_, (struct sockaddr*)&address, sizeof(address)) < 0) {
        perror("bind");
        return false;
    }

    // 4. Listen
    if (listen(server_fd_, SOMAXCONN) < 0) {
        perror("listen");
        return false;
    }

    // 5. Create Epoll Instance
    epoll_fd_ = epoll_create1(0);
    if (epoll_fd_ < 0) {
        perror("epoll_create1");
        return false;
    }

    // 6. Add server socket to epoll
    struct epoll_event ev;
    ev.events = EPOLLIN; // Level triggered for listener is fine
    ev.data.fd = server_fd_;
    if (epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, server_fd_, &ev) < 0) {
        perror("epoll_ctl: server_fd");
        return false;
    }

    std::cout << "[Server] Listening on port " << port_ << std::endl;
    return true;
}

void ExchangeServer::handle_new_connection() {
    struct sockaddr_in client_addr;
    socklen_t addr_len = sizeof(client_addr);
    int client_fd = accept(server_fd_, (struct sockaddr*)&client_addr, &addr_len);
    
    if (client_fd < 0) return;

    set_nonblocking(client_fd);

    // Disable Nagle's Algorithm (Low Latency)
    int flag = 1;
    setsockopt(client_fd, IPPROTO_TCP, TCP_NODELAY, &flag, sizeof(flag));

    // Register with epoll
    struct epoll_event ev;
    ev.events = EPOLLIN | EPOLLET; // Edge Triggered for efficiency
    ev.data.fd = client_fd;
    if (epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, client_fd, &ev) < 0) {
        close(client_fd);
        return;
    }

    clients_[client_fd] = {client_fd};
    std::cout << "[Server] Client connected: " << client_fd << " (Total: " << clients_.size() << ")" << std::endl;
}

void ExchangeServer::remove_client(int fd) {
    close(fd); // Automatically removes from epoll set
    clients_.erase(fd);
    std::cout << "[Server] Client disconnected: " << fd << std::endl;
}

void ExchangeServer::broadcast(const std::vector<uint8_t>& data) {
    if (clients_.empty()) return;

    // Iterate over all connected clients
    auto it = clients_.begin();
    while (it != clients_.end()) {
        int fd = it->first;
        ssize_t sent = send(fd, data.data(), data.size(), MSG_NOSIGNAL);

        if (sent < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                // Client send buffer is full (Slow Consumer)
                // In a real exchange, we might buffer or disconnect.
                // For this assignment, checking "Critical Thinking Q3", fair distribution matters.
                // Dropping slow consumers prevents blocking the ticker for others.
                std::cerr << "[Server] Slow consumer detected (buffer full), dropping client " << fd << std::endl;
                remove_client(fd);
                it = clients_.begin(); // Restart iterator safely (or handle carefully)
                continue; 
            } else {
                // Connection error
                remove_client(fd);
                it = clients_.begin(); 
                continue;
            }
        }
        ++it;
    }
}

void ExchangeServer::run() {
    struct epoll_event events[MAX_EVENTS];
    std::vector<uint8_t> msg_buffer;
    msg_buffer.reserve(256);

    uint64_t current_symbol = 0;
    
    // Rate Limiting Logic
    auto next_tick_time = std::chrono::steady_clock::now();
    auto tick_interval = std::chrono::nanoseconds(1000000000 / target_tick_rate_);

    std::cout << "[Server] Starting event loop..." << std::endl;

    while (true) {
        // 1. Process Network Events (Non-blocking check)
        // Timeout is 0 to return immediately so we can generate ticks
        int nfds = epoll_wait(epoll_fd_, events, MAX_EVENTS, 0); 
        
        for (int i = 0; i < nfds; ++i) {
            if (events[i].data.fd == server_fd_) {
                handle_new_connection();
            } else {
                // Client sent data (Subscription request?)
                // For this MVP, we just drain the read buffer so it doesn't hang.
                // Real implementation would parse subscription command.
                char buf[1024];
                ssize_t n = recv(events[i].data.fd, buf, sizeof(buf), 0);
                if (n <= 0 && errno != EAGAIN) {
                    remove_client(events[i].data.fd);
                }
            }
        }

        // 2. Generate and Broadcast Ticks
        auto now = std::chrono::steady_clock::now();
        if (now >= next_tick_time) {
            // Generate a batch of ticks to maintain throughput
            // (Simulates handling many symbols per cycle)
            for(int k=0; k<10; ++k) { 
                msg_buffer.clear();
                if (gbm_.generate_tick(current_symbol % 100, msg_buffer)) {
                    broadcast(msg_buffer);
                }
                current_symbol++;
            }
            next_tick_time += tick_interval;
        } else {
            // Don't spin 100% CPU if rate is low
            std::this_thread::yield(); 
        }
    }
}