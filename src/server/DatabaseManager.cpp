#include "DatabaseManager.h"
#include <cstring>
#include <iostream>
#include <sstream>

DatabaseManager::DatabaseManager(const std::string& db_path)
{
    int rc = sqlite3_open(db_path.c_str(), &db_);
    if (rc != SQLITE_OK) {
        std::cerr << "[DB] Failed to open database: " << sqlite3_errmsg(db_) << std::endl;
        db_ = nullptr;
        return;
    }
    createTables();
    std::cout << "[DB] Database opened: " << db_path << std::endl;
}

DatabaseManager::~DatabaseManager()
{
    if (db_) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
}

void DatabaseManager::createTables()
{
    const char* sql_users =
        "CREATE TABLE IF NOT EXISTS users ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  username TEXT UNIQUE NOT NULL,"
        "  password TEXT NOT NULL"
        ");";

    const char* sql_messages =
        "CREATE TABLE IF NOT EXISTS messages ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  username TEXT NOT NULL,"
        "  content TEXT NOT NULL,"
        "  timestamp DATETIME DEFAULT CURRENT_TIMESTAMP"
        ");";

    executeSQL(sql_users);
    executeSQL(sql_messages);
}

bool DatabaseManager::executeSQL(const std::string& sql)
{
    if (!db_) return false;
    char* err_msg = nullptr;
    int rc = sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &err_msg);
    if (rc != SQLITE_OK) {
        std::cerr << "[DB] SQL error: " << err_msg << "\n  SQL: " << sql << std::endl;
        sqlite3_free(err_msg);
        return false;
    }
    return true;
}

bool DatabaseManager::registerUser(const std::string& username, const std::string& password)
{
    std::lock_guard<std::mutex> lock(db_mutex_);
    if (!db_) return false;

    const char* sql = "INSERT INTO users (username, password) VALUES (?, ?);";
    sqlite3_stmt* stmt = nullptr;
    int rc = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        std::cerr << "[DB] prepare failed: " << sqlite3_errmsg(db_) << std::endl;
        return false;
    }

    sqlite3_bind_text(stmt, 1, username.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, password.c_str(), -1, SQLITE_TRANSIENT);

    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (rc == SQLITE_DONE) {
        std::cout << "[DB] User registered: " << username << std::endl;
        return true;
    }
    // SQLITE_CONSTRAINT indicates duplicate username
    std::cerr << "[DB] Register failed (possible duplicate username): " << sqlite3_errmsg(db_) << std::endl;
    return false;
}

bool DatabaseManager::loginUser(const std::string& username, const std::string& password)
{
    std::lock_guard<std::mutex> lock(db_mutex_);
    if (!db_) return false;

    const char* sql = "SELECT id FROM users WHERE username = ? AND password = ?;";
    sqlite3_stmt* stmt = nullptr;
    int rc = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) return false;

    sqlite3_bind_text(stmt, 1, username.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, password.c_str(), -1, SQLITE_TRANSIENT);

    rc = sqlite3_step(stmt);
    bool success = (rc == SQLITE_ROW);
    sqlite3_finalize(stmt);

    if (success) {
        std::cout << "[DB] User logged in: " << username << std::endl;
    }
    return success;
}

void DatabaseManager::storeMessage(const std::string& username, const std::string& content)
{
    std::lock_guard<std::mutex> lock(db_mutex_);
    if (!db_) return;

    const char* sql = "INSERT INTO messages (username, content) VALUES (?, ?);";
    sqlite3_stmt* stmt = nullptr;
    int rc = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) {
        std::cerr << "[DB] prepare failed: " << sqlite3_errmsg(db_) << std::endl;
        return;
    }

    sqlite3_bind_text(stmt, 1, username.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, content.c_str(), -1, SQLITE_TRANSIENT);

    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);

    if (rc != SQLITE_DONE) {
        std::cerr << "[DB] storeMessage failed: " << sqlite3_errmsg(db_) << std::endl;
    }
}

std::vector<MessageInfo> DatabaseManager::getRecentMessages(int limit)
{
    std::lock_guard<std::mutex> lock(db_mutex_);
    std::vector<MessageInfo> messages;
    if (!db_) return messages;

    std::string sql = "SELECT id, username, content, timestamp FROM messages "
                      "ORDER BY id DESC LIMIT ?;";
    sqlite3_stmt* stmt = nullptr;
    int rc = sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr);
    if (rc != SQLITE_OK) return messages;

    sqlite3_bind_int(stmt, 1, limit);

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        MessageInfo msg;
        msg.id = sqlite3_column_int(stmt, 0);
        msg.username = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        msg.content = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        msg.timestamp = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        messages.push_back(std::move(msg));
    }
    sqlite3_finalize(stmt);

    // Reverse to chronological order
    std::reverse(messages.begin(), messages.end());
    return messages;
}

std::vector<UserInfo> DatabaseManager::getAllUsers()
{
    std::lock_guard<std::mutex> lock(db_mutex_);
    std::vector<UserInfo> users;
    if (!db_) return users;

    const char* sql = "SELECT id, username FROM users ORDER BY id;";
    sqlite3_stmt* stmt = nullptr;
    int rc = sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr);
    if (rc != SQLITE_OK) return users;

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        UserInfo user;
        user.id = sqlite3_column_int(stmt, 0);
        user.username = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        users.push_back(std::move(user));
    }
    sqlite3_finalize(stmt);
    return users;
}
