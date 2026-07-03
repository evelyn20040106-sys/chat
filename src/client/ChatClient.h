#ifndef CHATCLIENT_H
#define CHATCLIENT_H

#include <winsock2.h>
#include <string>
#include <thread>
#include <atomic>
#include <functional>

// Chat client callback interface
class ChatClientCallback {
public:
    virtual void onLoginResult(bool success, const std::string& reason) = 0;
    virtual void onRegisterResult(bool success, const std::string& reason) = 0;
    virtual void onMessage(const std::string& username, const std::string& content) = 0;
    virtual void onHistoryMessage(const std::string& username, const std::string& content, const std::string& timestamp) = 0;
    virtual void onUserList(const std::vector<std::string>& users) = 0;
    virtual void onUserJoined(const std::string& username) = 0;
    virtual void onUserLeft(const std::string& username) = 0;
    virtual void onError(const std::string& msg) = 0;
    virtual void onDisconnected() = 0;
};

class ChatClient {
public:
    ChatClient(ChatClientCallback* callback = nullptr);
    ~ChatClient();

    // Connect to server
    bool connect(const std::string& host, int port);

    // Disconnect
    void disconnect();

    // Send login request
    void login(const std::string& username, const std::string& password);

    // Send register request
    void reg(const std::string& username, const std::string& password);

    // Send a chat message
    void sendMessage(const std::string& content);

    // Whether connected
    bool isConnected() const { return connected_; }

    void setCallback(ChatClientCallback* cb) { callback_ = cb; }

private:
    // Receive thread function
    void recvThreadFunc();

    // Send one line of data
    void sendLine(const std::string& line);

    // Process a received line
    void handleLine(const std::string& line);

    SOCKET sock_ = INVALID_SOCKET;
    std::atomic<bool> connected_{false};
    std::thread recv_thread_;
    ChatClientCallback* callback_ = nullptr;
};

#endif // CHATCLIENT_H
