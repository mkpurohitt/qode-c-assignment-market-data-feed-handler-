#ifndef EXCHANGE_SERVER_H
#define EXCHANGE_SERVER_H

#include <vector>
#include <map>
#include <cstdint>
#include <string>
#include <sys/epoll.h>
#include "gbm_generator.h"

class ExchangeServer {
public:
    ExchangeServer(uint16_t port, size_t num_symbols = 100);
    ~ExchangeServer();

    // Initialize socket and epoll
    bool init();
    
    // Main event loop
    void run();

    void set_tick_rate(uint32_t ticks_per_second);

private:
    uint16_t port_;
    int server_fd_;
    int epoll_fd_;
    
    GBMGenerator gbm_;
    uint32_t target_tick_rate_;
    
    // Track connected clients
    struct ClientContext {
        int fd;
        // Could add output buffer here for robust slow-consumer handling
    };
    std::map<int, ClientContext> clients_;

    // Helpers
    void handle_new_connection();
    void remove_client(int fd);
    void set_nonblocking(int fd);
    void broadcast(const std::vector<uint8_t>& data);
};

#endif // EXCHANGE_SERVER_H