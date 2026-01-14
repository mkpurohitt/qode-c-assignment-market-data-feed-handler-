#include "exchange_server.h"
#include <iostream>
#include <cstdlib>

int main(int argc, char* argv[]) {
    uint16_t port = 9876;
    if (argc > 1) {
        port = static_cast<uint16_t>(std::atoi(argv[1]));
    }

    ExchangeServer server(port, 100); // 100 symbols

    if (!server.init()) {
        std::cerr << "Failed to initialize server" << std::endl;
        return 1;
    }

    server.run();
    return 0;
}