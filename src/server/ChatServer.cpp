#include "ChatServer.h"
#include "Session.h"
#include <iostream>
#include <sstream>

ChatServer::ChatServer(int port, const std::string& db_path)
    : port_(port)
    , db_manager_(db_path)
    , thread_pool_(4, 16, std::chrono::seconds(60))
{
    // Initialize Winsock
    WSADATA wsa_data;
    int rc = WSAStartup(MAKEWORD(2, 2), &wsa_data);
    if (rc != 0) {
        std::cerr << "[Server] WSAStartup failed: " << rc << std::endl;
    }
}

ChatServer::~ChatServer()
{
    stop();
    WSACleanup();
}

bool ChatServer::start()
{
    listen_sock_ = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_sock_ == INVALID_SOCKET) {
        std::cerr << "[Server] socket() failed: " << WSAGetLastError() << std::endl;
        return false;
    }

    // Allow address reuse
    int opt = 1;
    setsockopt(listen_sock_, SOL_SOCKET, SO_REUSEADDR,
               reinterpret_cast<const char*>(&opt), sizeof(opt));

    sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(static_cast<u_short>(port_));

    if (bind(listen_sock_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        std::cerr << "[Server] bind() failed on port " << port_
                  << ": " << WSAGetLastError() << std::endl;
        closesocket(listen_sock_);
        return false;
    }

    if (listen(listen_sock_, SOMAXCONN) == SOCKET_ERROR) {
        std::cerr << "[Server] listen() failed: " << WSAGetLastError() << std::endl;
        closesocket(listen_sock_);
        return false;
    }

    running_ = true;
    std::cout << "\n===========================================" << std::endl;
    std::cout << "  Chat Server started on port " << port_ << std::endl;
    std::cout << "  Database: chat.db" << std::endl;
    std::cout << "===========================================\n" << std::endl;

    // Run accept loop in a separate thread
    std::thread accept_thread(&ChatServer::acceptLoop, this);
    accept_thread.detach();

    return true;
}

void ChatServer::stop()
{
    if (!running_.exchange(false)) return;  // Already stopped

    // Stop accepting new connections
    if (listen_sock_ != INVALID_SOCKET) {
        closesocket(listen_sock_);
        listen_sock_ = INVALID_SOCKET;
    }

    // Collect all sessions and remove them from the map (under mutex)
    std::vector<std::shared_ptr<Session>> all_sessions;
    {
        std::lock_guard<std::mutex> lock(sessions_mutex_);
        all_sessions.reserve(sessions_.size());
        for (auto& [sock, session] : sessions_) {
            all_sessions.push_back(std::move(session));
        }
        sessions_.clear();
    }

    // Now stop all sessions outside the mutex.
    // This closes their sockets, which wakes up read threads.
    // Each read thread will detect stopped_ and exit cleanly.
    for (auto& session : all_sessions) {
        session->stop();
    }
}

void ChatServer::acceptLoop()
{
    while (running_) {
        sockaddr_in client_addr;
        int addr_len = sizeof(client_addr);
        SOCKET client_sock = accept(listen_sock_,
                                    reinterpret_cast<sockaddr*>(&client_addr),
                                    &addr_len);

        if (client_sock == INVALID_SOCKET) {
            if (running_) {
                std::cerr << "[Server] accept() failed: " << WSAGetLastError() << std::endl;
            }
            continue;
        }

        std::cout << "[Server] New connection: "
                  << inet_ntoa(client_addr.sin_addr) << ":"
                  << ntohs(client_addr.sin_port) << std::endl;

        // Queue the client handling to the thread pool
        thread_pool_.enqueue([this, client_sock]() {
            handleNewClient(client_sock);
        });
    }
}

void ChatServer::handleNewClient(SOCKET client_sock)
{
    try {
        auto session = std::make_shared<Session>(client_sock, this);
        session->start();

        // Register in session map
        {
            std::lock_guard<std::mutex> lock(sessions_mutex_);
            sessions_[client_sock] = session;
        }
    } catch (const std::exception& e) {
        std::cerr << "[Server] handleNewClient error: " << e.what() << std::endl;
        closesocket(client_sock);
    } catch (...) {
        std::cerr << "[Server] handleNewClient unknown error!" << std::endl;
        closesocket(client_sock);
    }
}

void ChatServer::addLoggedInSession(std::shared_ptr<Session> session)
{
    // Session was already added to sessions_ via handleNewClient
    broadcastUserList();
}

void ChatServer::removeSession(std::shared_ptr<Session> session)
{
    {
        std::lock_guard<std::mutex> lock(sessions_mutex_);
        sessions_.erase(session->socket());
    }

    if (session->isLoggedIn()) {
        std::string msg = "USER_LEFT|" + session->username();
        broadcastMessage(msg);
        broadcastUserList();
    }
}

void ChatServer::broadcastMessage(const std::string& message,
                                   std::shared_ptr<Session> exclude)
{
    std::lock_guard<std::mutex> lock(sessions_mutex_);
    for (auto& [sock, session] : sessions_) {
        if (session != exclude && session->isLoggedIn()) {
            session->sendMessage(message);
        }
    }
}

void ChatServer::broadcastUserList()
{
    std::string user_list = "USER_LIST";
    {
        std::lock_guard<std::mutex> lock(sessions_mutex_);
        for (auto& [sock, session] : sessions_) {
            if (session->isLoggedIn()) {
                user_list += "|" + session->username();
            }
        }
    }

    std::lock_guard<std::mutex> lock(sessions_mutex_);
    for (auto& [sock, session] : sessions_) {
        if (session->isLoggedIn()) {
            session->sendMessage(user_list);
        }
    }
}
