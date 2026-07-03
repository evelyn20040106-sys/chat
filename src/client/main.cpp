#include "ChatClient.h"
#include <iostream>
#include <thread>
#include <chrono>
#include <conio.h>
#include <sstream>
#include <mutex>
#include <vector>

class ConsoleUI : public ChatClientCallback {
public:
    void run()
    {
        showTitle();

        // Connect to server
        std::string host;
        std::string port_str;
        std::cout << "Server IP (default 127.0.0.1): ";
        std::getline(std::cin, host);
        if (host.empty()) host = "127.0.0.1";

        std::cout << "Server Port (default 8888): ";
        std::getline(std::cin, port_str);
        int port = port_str.empty() ? 8888 : std::stoi(port_str);

        if (!client_.connect(host, port)) {
            std::cout << "\nFailed to connect to server!\n";
            std::cout << "Press any key to exit...";
            _getch();
            return;
        }
        std::cout << "\nConnected to " << host << ":" << port << "!\n";
        client_.setCallback(this);

        // Login / Register
        if (!loginOrRegister()) {
            client_.disconnect();
            return;
        }

        // Enter chat main loop
        chatLoop();
    }

private:
    ChatClient client_;
    std::string username_;
    std::atomic<bool> logged_in_{false};

    void showTitle()
    {
        system("cls");
        std::cout << "========================================\n";
        std::cout << "          C++ Chat Client\n";
        std::cout << "========================================\n\n";
    }

    bool loginOrRegister()
    {
        while (true) {
            std::cout << "\n--- Menu ---\n";
            std::cout << "1. Login\n";
            std::cout << "2. Register\n";
            std::cout << "3. Exit\n";
            std::cout << "Choose: ";

            std::string choice;
            std::getline(std::cin, choice);

            std::string user, pass;
            if (choice == "1") {
                std::cout << "Username: ";
                std::getline(std::cin, user);
                std::cout << "Password: ";
                std::getline(std::cin, pass);
                username_ = user;
                waiting_ = true;
                client_.login(user, pass);
                waitForResponse();
                if (logged_in_) return true;
            } else if (choice == "2") {
                std::cout << "Username: ";
                std::getline(std::cin, user);
                std::cout << "Password: ";
                std::getline(std::cin, pass);
                waiting_ = true;
                client_.reg(user, pass);
                waitForResponse();
                if (reg_ok_) {
                    std::cout << "\nRegistration successful! Logging in...\n";
                    username_ = user;
                    waiting_ = true;
                    client_.login(user, pass);
                    waitForResponse();
                    if (logged_in_) return true;
                }
            } else if (choice == "3") {
                return false;
            }
        }
    }

    void chatLoop()
    {
        system("cls");
        std::cout << "========================================\n";
        std::cout << "  Welcome, " << username_ << "!\n";
        std::cout << "  Type 'quit' to exit\n";
        std::cout << "========================================\n\n";

        // Main thread handles input.
        // Network callbacks (in recv thread) print messages directly.
        std::string input;
        while (logged_in_) {
            std::cout << ">> " << std::flush;

            if (!std::getline(std::cin, input)) break;

            if (input == "quit" || input == "exit") {
                break;
            } else if (!input.empty()) {
                client_.sendMessage(input);
            }
        }

        logged_in_ = false;
        client_.disconnect();
    }

    // ---------- Callback implementations ----------
    // All callbacks run in the network recv thread.
    // They print messages directly to cout.

    std::mutex cout_mutex_;

    template<typename... Args>
    void safePrint(Args&&... args)
    {
        std::lock_guard<std::mutex> lock(cout_mutex_);
        (std::cout << ... << std::forward<Args>(args));
        std::cout << std::flush;
    }

    std::atomic<bool> waiting_{false};
    std::atomic<bool> reg_ok_{false};

    void waitForResponse()
    {
        int tries = 0;
        while (waiting_ && tries < 100) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            tries++;
        }
    }

    void onLoginResult(bool success, const std::string& reason) override
    {
        waiting_ = false;
        if (success) {
            logged_in_ = true;
            safePrint("\n[Login successful!]\n");
        } else {
            safePrint("\n[Login failed] ", reason, "\n");
        }
    }

    void onRegisterResult(bool success, const std::string& reason) override
    {
        waiting_ = false;
        reg_ok_ = success;
        if (success) {
            safePrint("\n[Registration successful!]\n");
        } else {
            safePrint("\n[Registration failed] ", reason, "\n");
        }
    }

    void onMessage(const std::string& user, const std::string& content) override
    {
        safePrint("\r", user, ": ", content, "\n>> ");
    }

    void onHistoryMessage(const std::string& user, const std::string& content, const std::string& timestamp) override
    {
        safePrint("\r[History] ", user, ": ", content, "\n");
    }

    void onUserList(const std::vector<std::string>& users) override
    {
        std::string msg = "[Online: ";
        for (size_t i = 0; i < users.size(); ++i) {
            if (i > 0) msg += ", ";
            msg += users[i];
        }
        msg += "]\n";
        safePrint("\r", msg);
    }

    void onUserJoined(const std::string& username) override
    {
        safePrint("\r*** ", username, " joined ***\n");
    }

    void onUserLeft(const std::string& username) override
    {
        safePrint("\r*** ", username, " left ***\n");
    }

    void onError(const std::string& msg) override
    {
        safePrint("\r[Error] ", msg, "\n");
    }

    void onDisconnected() override
    {
        logged_in_ = false;
        safePrint("\n[Disconnected from server]\n");
    }
};

int main()
{
    ConsoleUI ui;
    ui.run();
    return 0;
}
