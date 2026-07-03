#ifndef CHATSERVER_H
#define CHATSERVER_H

#include <winsock2.h>
#include <string>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>
#include "ThreadPool.h"
#include "DatabaseManager.h"

class Session;

class ChatServer {
public:
    ChatServer(int port = 8888,
               const std::string& db_path = "chat.db");
    ~ChatServer();

    // Start the server (blocking)
    bool start();

    // Stop the server
    void stop();

    // Get the database reference
    DatabaseManager& database() { return db_manager_; }

    // Register / remove logged-in sessions
    void addLoggedInSession(std::shared_ptr<Session> session);
    void removeSession(std::shared_ptr<Session> session);

    // Broadcast message to all online users
    void broadcastMessage(const std::string& message,
                          std::shared_ptr<Session> exclude = nullptr);

    // Broadcast user list
    void broadcastUserList();

    // Get the thread pool
    ThreadPool& threadPool() { return thread_pool_; }

private:
    // Accept client connection loop
    void acceptLoop();

    // Handle a new client connection
    void handleNewClient(SOCKET client_sock);

    int port_;
    SOCKET listen_sock_ = INVALID_SOCKET;
    std::atomic<bool> running_{false};

    ThreadPool thread_pool_;
    DatabaseManager db_manager_;

    // All logged-in sessions
    std::unordered_map<SOCKET, std::shared_ptr<Session>> sessions_;
    std::mutex sessions_mutex_;
};

#endif // CHATSERVER_H
