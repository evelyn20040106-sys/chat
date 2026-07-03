#include "Session.h"
#include "ChatServer.h"
#include <iostream>
#include <sstream>

Session::Session(SOCKET sock, ChatServer* server)
    : sock_(sock), server_(server)
{
}

Session::~Session()
{
    stop();
}

void Session::stop()
{
    if (stopped_.exchange(true)) return;  // Already stopped

    if (sock_ != INVALID_SOCKET) {
        closesocket(sock_);
        sock_ = INVALID_SOCKET;
    }

    if (read_thread_.joinable()) {
        // CRITICAL: never join the current thread (self-join = abort)
        if (read_thread_.get_id() == std::this_thread::get_id()) {
            read_thread_.detach();
        } else {
            read_thread_.join();
        }
    }
}

void Session::start()
{
    // Start read thread using std::thread (proper C++ runtime init)
    // The thread keeps the Session alive via shared_from_this()
    auto self = shared_from_this();
    read_thread_ = std::thread([self, this]() {
        try {
            readLoop();
        } catch (const std::exception& e) {
            std::cerr << "[Session] Thread exception: " << e.what() << std::endl;
        } catch (...) {
            std::cerr << "[Session] Thread unknown exception!" << std::endl;
        }
    });
}

void Session::sendMessage(const std::string& msg)
{
    if (stopped_) return;
    std::string to_send = msg + "\n";
    send(sock_, to_send.c_str(), (int)to_send.size(), 0);
}

void Session::readLoop()
{
    char buf[4096];

    while (!stopped_) {
        int ret = recv(sock_, buf, sizeof(buf) - 1, 0);
        if (ret > 0) {
            buf[ret] = '\0';
            read_buffer_ += buf;

            // Process line by line
            size_t pos;
            while ((pos = read_buffer_.find('\n')) != std::string::npos) {
                std::string line = read_buffer_.substr(0, pos);
                // Remove trailing \r
                if (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }
                read_buffer_.erase(0, pos + 1);

                if (!line.empty()) {
                    handleLine(line);
                }
            }
        } else if (ret == 0) {
            // Client gracefully disconnected
            std::cout << "[Session] Client disconnected: " << username_
                      << " (sock=" << sock_ << ")" << std::endl;
            server_->removeSession(shared_from_this());
            break;
        } else {
            // Socket error
            int err = WSAGetLastError();
            // WSAESHUTDOWN or WSAENOTSOCK means socket was closed by stop()
            if (stopped_ || err == WSAESHUTDOWN || err == WSAENOTSOCK) {
                break;
            }
            std::cout << "[Session] Socket error on " << username_
                      << ": " << err << std::endl;
            server_->removeSession(shared_from_this());
            break;
        }
    }
}

void Session::handleLine(const std::string& line)
{
    std::cout << "[Session] Received: " << line << std::endl;

    // Protocol format: COMMAND|param1|param2
    std::istringstream iss(line);
    std::string cmd;
    std::getline(iss, cmd, '|');

    if (cmd == "LOGIN") {
        std::string user, pass;
        std::getline(iss, user, '|');
        std::getline(iss, pass, '|');
        handleLogin(user, pass);
    } else if (cmd == "REGISTER") {
        std::string user, pass;
        std::getline(iss, user, '|');
        std::getline(iss, pass, '|');
        handleRegister(user, pass);
    } else if (cmd == "MSG") {
        // Read remaining content (may contain '|')
        std::string content;
        std::getline(iss, content, '\0');
        // Remove leading '|' if present
        if (!content.empty() && content[0] == '|') {
            content = content.substr(1);
        }
        handleChatMessage(content);
    } else {
        sendMessage("ERROR|Unknown command");
    }
}

void Session::handleLogin(const std::string& user, const std::string& pass)
{
    if (server_->database().loginUser(user, pass)) {
        logged_in_ = true;
        username_ = user;
        server_->addLoggedInSession(shared_from_this());
        sendMessage("LOGIN_OK");

        std::cout << "[Server] User logged in: " << user << std::endl;

        // Send recent message history
        auto history = server_->database().getRecentMessages(20);
        for (const auto& msg : history) {
            sendMessage("HISTORY|" + msg.username + "|" + msg.content + "|" + msg.timestamp);
        }

        // Broadcast user list to everyone
        server_->broadcastUserList();
    } else {
        sendMessage("LOGIN_FAIL|用户名或密码错误");
    }
}

void Session::handleRegister(const std::string& user, const std::string& pass)
{
    if (server_->database().registerUser(user, pass)) {
        sendMessage("REGISTER_OK");
        std::cout << "[Server] User registered: " << user << std::endl;
    } else {
        sendMessage("REGISTER_FAIL|用户名已存在");
    }
}

void Session::handleChatMessage(const std::string& content)
{
    if (!logged_in_) {
        sendMessage("ERROR|请先登录");
        return;
    }

    if (content.empty()) return;

    // Store in the database
    server_->database().storeMessage(username_, content);

    // Broadcast to all online clients
    std::string broadcast = "MSG|" + username_ + "|" + content;
    server_->broadcastMessage(broadcast, shared_from_this());
}
