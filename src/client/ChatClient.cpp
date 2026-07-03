#include "ChatClient.h"
#include <iostream>
#include <sstream>
#include <vector>

ChatClient::ChatClient(ChatClientCallback* callback)
    : callback_(callback)
{
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
}

ChatClient::~ChatClient()
{
    disconnect();
    WSACleanup();
}

bool ChatClient::connect(const std::string& host, int port)
{
    sock_ = socket(AF_INET, SOCK_STREAM, 0);
    if (sock_ == INVALID_SOCKET) {
        std::cerr << "[Client] socket() failed: " << WSAGetLastError() << std::endl;
        return false;
    }

    // Resolve hostname
    hostent* he = gethostbyname(host.c_str());
    if (!he) {
        std::cerr << "[Client] Cannot resolve host: " << host << std::endl;
        closesocket(sock_);
        return false;
    }

    sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<u_short>(port));
    memcpy(&addr.sin_addr, he->h_addr_list[0], he->h_length);

    if (::connect(sock_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        std::cerr << "[Client] connect() failed: " << WSAGetLastError() << std::endl;
        closesocket(sock_);
        return false;
    }

    connected_ = true;
    recv_thread_ = std::thread(&ChatClient::recvThreadFunc, this);
    return true;
}

void ChatClient::disconnect()
{
    connected_ = false;
    if (sock_ != INVALID_SOCKET) {
        closesocket(sock_);
        sock_ = INVALID_SOCKET;
    }
    if (recv_thread_.joinable()) {
        recv_thread_.join();
    }
}

void ChatClient::login(const std::string& username, const std::string& password)
{
    sendLine("LOGIN|" + username + "|" + password);
}

void ChatClient::reg(const std::string& username, const std::string& password)
{
    sendLine("REGISTER|" + username + "|" + password);
}

void ChatClient::sendMessage(const std::string& content)
{
    sendLine("MSG|" + content);
}

void ChatClient::sendLine(const std::string& line)
{
    if (!connected_) return;
    std::string to_send = line + "\n";
    send(sock_, to_send.c_str(), static_cast<int>(to_send.size()), 0);
}

void ChatClient::recvThreadFunc()
{
    std::string buffer;
    char buf[4096];

    while (connected_) {
        int ret = recv(sock_, buf, sizeof(buf) - 1, 0);
        if (ret > 0) {
            buf[ret] = '\0';
            buffer += buf;

            size_t pos;
            while ((pos = buffer.find('\n')) != std::string::npos) {
                std::string line = buffer.substr(0, pos);
                if (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }
                buffer.erase(0, pos + 1);

                if (!line.empty()) {
                    handleLine(line);
                }
            }
        } else {
            // Disconnected
            connected_ = false;
            if (callback_) {
                callback_->onDisconnected();
            }
            break;
        }
    }
}

void ChatClient::handleLine(const std::string& line)
{
    if (!callback_) return;

    std::istringstream iss(line);
    std::string cmd;
    std::getline(iss, cmd, '|');

    if (cmd == "LOGIN_OK") {
        callback_->onLoginResult(true, "");
    } else if (cmd == "LOGIN_FAIL") {
        std::string reason;
        std::getline(iss, reason, '|');
        callback_->onLoginResult(false, reason);
    } else if (cmd == "REGISTER_OK") {
        callback_->onRegisterResult(true, "");
    } else if (cmd == "REGISTER_FAIL") {
        std::string reason;
        std::getline(iss, reason, '|');
        callback_->onRegisterResult(false, reason);
    } else if (cmd == "MSG") {
        std::string user, content;
        std::getline(iss, user, '|');
        std::getline(iss, content, '|');
        callback_->onMessage(user, content);
    } else if (cmd == "HISTORY") {
        std::string user, content, ts;
        std::getline(iss, user, '|');
        std::getline(iss, content, '|');
        std::getline(iss, ts, '|');
        callback_->onHistoryMessage(user, content, ts);
    } else if (cmd == "USER_LIST") {
        std::vector<std::string> users;
        std::string user;
        while (std::getline(iss, user, '|')) {
            if (!user.empty()) users.push_back(user);
        }
        callback_->onUserList(users);
    } else if (cmd == "USER_JOINED") {
        std::string user;
        std::getline(iss, user, '|');
        callback_->onUserJoined(user);
    } else if (cmd == "USER_LEFT") {
        std::string user;
        std::getline(iss, user, '|');
        callback_->onUserLeft(user);
    } else if (cmd == "ERROR") {
        std::string msg;
        std::getline(iss, msg, '|');
        callback_->onError(msg);
    }
}
