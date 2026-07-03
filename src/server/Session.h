#ifndef SESSION_H
#define SESSION_H

#include <winsock2.h>
#include <string>
#include <functional>
#include <memory>
#include <thread>
#include <atomic>

class ChatServer;

// Represents a client connection
class Session : public std::enable_shared_from_this<Session> {
public:
    Session(SOCKET sock, ChatServer* server);
    ~Session();

    // Start session, begin reading client data
    void start();

    // Send a message to this client
    void sendMessage(const std::string& msg);

    // Get the username
    const std::string& username() const { return username_; }

    // Whether logged in
    bool isLoggedIn() const { return logged_in_; }

    void setLoggedIn(bool v) { logged_in_ = v; }
    void setUsername(const std::string& name) { username_ = name; }

    // Get the raw socket
    SOCKET socket() const { return sock_; }

    // Mark session as stopped and close socket
    void stop();

private:
    // Process a complete line of received data
    void handleLine(const std::string& line);

    // Handle login
    void handleLogin(const std::string& username, const std::string& password);

    // Handle registration
    void handleRegister(const std::string& username, const std::string& password);

    // Handle chat message
    void handleChatMessage(const std::string& content);

    // Read loop runs in a separate thread
    void readLoop();

    SOCKET sock_;
    ChatServer* server_;
    std::string username_;
    std::atomic<bool> logged_in_{false};
    std::atomic<bool> stopped_{false};
    std::string read_buffer_;  // Accumulated received data
    std::thread read_thread_;
};

#endif // SESSION_H
