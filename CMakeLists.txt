cmake_minimum_required(VERSION 3.10)
project(MarketFeedHandler)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Compiler flags for performance [cite: 298]
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O3 -Wall -Wextra -pthread -march=native")

# Include directories
include_directories(src/common)

# Server Source
add_executable(exchange_server
    src/server/main.cpp
    src/server/exchange_server.cpp
    src/server/gbm_generator.cpp
)

# Client Source
add_executable(feed_handler
    src/client/main.cpp
    src/client/feed_handler.cpp
    src/client/parser.cpp
)