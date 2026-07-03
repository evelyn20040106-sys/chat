cmake_minimum_required(VERSION 3.16)
project(ChatApp LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# SQLite3 source path (https://www.sqlite.org/amalgamation.html)
set(SQLITE3_DIR "${CMAKE_SOURCE_DIR}/third_party/sqlite3/sqlite-amalgamation-3530300")

# Build SQLite3 as a static library
add_library(sqlite3 STATIC "${SQLITE3_DIR}/sqlite3.c")
target_include_directories(sqlite3 PUBLIC "${SQLITE3_DIR}")

# ========== Server ==========
add_executable(ChatServer
    src/server/main.cpp
    src/server/ThreadPool.cpp
    src/server/DatabaseManager.cpp
    src/server/ChatServer.cpp
    src/server/Session.cpp
)

target_include_directories(ChatServer PRIVATE src/server)
target_link_libraries(ChatServer PRIVATE sqlite3 ws2_32)

# ========== Client ==========
add_executable(ChatClient
    src/client/main.cpp
    src/client/ChatClient.cpp
)

target_include_directories(ChatClient PRIVATE src/client)
target_link_libraries(ChatClient PRIVATE ws2_32)
