#include "feed_handler.h"
#include <iostream>
#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <thread>
#include <chrono>
#include <cstring>

#define MAX_EVENTS 10
#define RECV_BUFFER_SIZE (4 * 1024 * 1024) // 4MB Buffer [cite: 96]

FeedHandler::FeedHandler(Parser& parser) 
    : parser_(parser), socket_fd_(-1), epoll_fd_(-1), running_(false), connected_(false) {
    read_buffer_.resize(65536); // 64KB chunk size for initial reads
}

FeedHandler::~FeedHandler() {
    stop();
    if (epoll_fd_ >= 0) close(epoll_fd_);
}

void FeedHandler::stop() {
    running_ = false;
}

bool FeedHandler::start(const std::string& host, uint16_t port) {
    host_ = host;
    port_ = port;
    running_ = true;
    
    // Create epoll instance once
    epoll_fd_ = epoll_create1(0);
    if (epoll_fd_ < 0) {
        perror("epoll_create1");
        return false;
    }
    
    return true;
}

void FeedHandler::configure_socket() {
    if (socket_fd_ < 0) return;

    // 1. Non-blocking mode
    int flags = fcntl(socket_fd_, F_GETFL, 0);
    fcntl(socket_fd_, F_SETFL, flags | O_NONBLOCK);

    // 2. Disable Nagle's Algorithm (TCP_NODELAY) [cite: 95]
    int flag = 1;
    setsockopt(socket_fd_, IPPROTO_TCP, TCP_NODELAY, &flag, sizeof(flag));

    // 3. Set Receive Buffer to 4MB [cite: 96]
    int buf_size = RECV_BUFFER_SIZE;
    setsockopt(socket_fd_, SOL_SOCKET, SO_RCVBUF, &buf_size, sizeof(buf_size));
}

bool FeedHandler::connect_to_server() {
    if (socket_fd_ >= 0) close(socket_fd_);

    std::cout << "[Client] Connecting to " << host_ << ":" << port_ << "..." << std::endl;

    socket_fd_ = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd_ < 0) return false;

    struct sockaddr_in serv_addr;
    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(port_);

    if (inet_pton(AF_INET, host_.c_str(), &serv_addr.sin_addr) <= 0) {
        std::cerr << "[Client] Invalid address" << std::endl;
        return false;
    }

    // Blocking connect for simplicity (or non-blocking with select/poll)
    if (connect(socket_fd_, (struct sockaddr*)&serv_addr, sizeof(serv_addr)) < 0) {
        return false;
    }

    configure_socket();

    // Add to epoll
    struct epoll_event ev;
    ev.events = EPOLLIN | EPOLLET | EPOLLRDHUP; // Edge Triggered
    ev.data.fd = socket_fd_;
    if (epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, socket_fd_, &ev) < 0) {
        perror("epoll_ctl");
        close(socket_fd_);
        return false;
    }

    connected_ = true;
    std::cout << "[Client] Connected!" << std::endl;
    
    // Optional: Send subscription request here
    send_subscription_request();
    
    return true;
}

void FeedHandler::send_subscription_request() {
    // Simple implementation of protocol [cite: 100-103]
    // In a real scenario, we'd pass the actual list of symbols
    SubscriptionRequest req;
    req.command = CMD_SUBSCRIBE;
    req.count = 100; // Subscribe to 100 symbols
    
    // Send header
    send(socket_fd_, &req, sizeof(req), MSG_NOSIGNAL);
    
    // Send dummy symbol IDs (0 to 99)
    std::vector<uint16_t> symbols(100);
    for(int i=0; i<100; ++i) symbols[i] = i;
    send(socket_fd_, symbols.data(), symbols.size() * sizeof(uint16_t), MSG_NOSIGNAL);
}

void FeedHandler::close_connection() {
    if (socket_fd_ >= 0) {
        epoll_ctl(epoll_fd_, EPOLL_CTL_DEL, socket_fd_, nullptr);
        close(socket_fd_);
        socket_fd_ = -1;
    }
    connected_ = false;
}

void FeedHandler::run() {
    struct epoll_event events[MAX_EVENTS];
    int retry_delay = 1;

    while (running_) {
        // 1. Ensure Connection
        if (!connected_) {
            if (!connect_to_server()) {
                // Exponential backoff logic 
                std::this_thread::sleep_for(std::chrono::seconds(retry_delay));
                retry_delay = std::min(retry_delay * 2, 60); // Max 60s
                continue;
            }
            retry_delay = 1; // Reset on success
        }

        // 2. Wait for events
        int nfds = epoll_wait(epoll_fd_, events, MAX_EVENTS, 100); // 100ms timeout

        for (int i = 0; i < nfds; ++i) {
            if (events[i].events & (EPOLLRDHUP | EPOLLHUP | EPOLLERR)) {
                std::cerr << "[Client] Connection dropped." << std::endl;
                close_connection();
            }
            else if (events[i].events & EPOLLIN) {
                // Drain the socket (Edge Triggered requires reading until EAGAIN)
                while (true) {
                    ssize_t count = recv(socket_fd_, read_buffer_.data(), read_buffer_.size(), 0);
                    
                    if (count == -1) {
                        if (errno == EAGAIN || errno == EWOULDBLOCK) {
                            break; // All data read
                        } else {
                            close_connection();
                            break;
                        }
                    } else if (count == 0) {
                        // Remote closed connection
                        close_connection();
                        break;
                    }

                    // Pass data to parser
                    parser_.parse(read_buffer_.data(), count);
                }
            }
        }
    }
}