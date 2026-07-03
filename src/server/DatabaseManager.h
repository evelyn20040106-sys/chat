#ifndef DATABASEMANAGER_H
#define DATABASEMANAGER_H

#include <mutex>
#include <string>
#include <vector>
#include <sqlite3.h>

struct UserInfo {
    int id;
    std::string username;
};

struct MessageInfo {
    int id;
    std::string username;
    std::string content;
    std::string timestamp;
};

class DatabaseManager {
public:
    explicit DatabaseManager(const std::string& db_path = "chat.db");
    ~DatabaseManager();

    // Disable copy
    DatabaseManager(const DatabaseManager&) = delete;
    DatabaseManager& operator=(const DatabaseManager&) = delete;

    // User registration, returns true on success
    bool registerUser(const std::string& username, const std::string& password);

    // User login verification, returns true on success
    bool loginUser(const std::string& username, const std::string& password);

    // Store a chat message
    void storeMessage(const std::string& username, const std::string& content);

    // Get the most recent N messages
    std::vector<MessageInfo> getRecentMessages(int limit = 50);

    // Get all registered users
    std::vector<UserInfo> getAllUsers();

private:
    void createTables();
    bool executeSQL(const std::string& sql);
    sqlite3* db_ = nullptr;
    std::mutex db_mutex_;  // SQLite is not fully thread-safe, need a mutex
};

#endif // DATABASEMANAGER_H
