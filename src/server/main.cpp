#include "ChatServer.h"
#include <iostream>
#include <csignal>

std::unique_ptr<ChatServer> g_server;

void signalHandler(int)
{
    std::cout << "\n[Server] Shutting down..." << std::endl;
    if (g_server) {
        g_server->stop();
    }
    exit(0);
}

int main()
{
    // Register signal handler
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);

    int port = 8888;

    std::cout << "=== Chat Server ===" << std::endl;
    std::cout << "Port (default 8888): ";
    std::string input;
    std::getline(std::cin, input);
    if (!input.empty()) {
        port = std::stoi(input);
    }

    g_server = std::make_unique<ChatServer>(port, "chat.db");

    if (!g_server->start()) {
        std::cerr << "Failed to start server!" << std::endl;
        return 1;
    }

    // Main thread waits for quit command
    std::cout << "Type 'quit' to stop server: ";
    while (true) {
        std::string cmd;
        std::getline(std::cin, cmd);
        if (cmd == "quit") {
            break;
        }
    }

    g_server->stop();
    std::cout << "Server stopped. Goodbye!" << std::endl;
    return 0;
}
