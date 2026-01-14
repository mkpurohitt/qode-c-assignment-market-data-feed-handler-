#ifndef FEED_HANDLER_H
#define FEED_HANDLER_H

#include <string>
#include <vector>
#include <atomic>
#include <sys/epoll.h>
#include "parser.h"

class FeedHandler {
public:
    FeedHandler(Parser& parser);
    ~FeedHandler();

    // Connect to the exchange server
    bool start(const std::string& host, uint16_t port);
    
    // Main loop (blocks thread)
    void run();
    
    // Stop the loop
    void stop();

    bool is_connected() const { return connected_; }

private:
    Parser& parser_;
    std::string host_;
    uint16_t port_;
    
    int socket_fd_;
    int epoll_fd_;
    std::atomic<bool> running_;
    std::atomic<bool> connected_;

    // Buffer for socket reads
    std::vector<uint8_t> read_buffer_;

    // Connection Helpers
    bool connect_to_server();
    void configure_socket();
    void send_subscription_request();
    
    // Cleanup
    void close_connection();
};

#endif // FEED_HANDLER_H