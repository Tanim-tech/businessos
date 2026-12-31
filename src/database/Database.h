#pragma once
#include <cstdint>
#include <string>

struct sqlite3;
struct sqlite3_stmt;

// One prepared SQL statement. Values are bound to "?" marks, never pasted
// into the SQL text, so user input cannot change the query (SQL injection).
// The destructor frees the statement automatically (RAII).
class Statement {
public:
    Statement(sqlite3* db, const std::string& sql);
    ~Statement();
    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;

    Statement& bind(std::int64_t value);
    Statement& bind(int value) { return bind(static_cast<std::int64_t>(value)); }
    Statement& bind(const std::string& value);
    Statement& bindNull();

    bool step();                       // true while there is another row
    void run();                        // for INSERT, UPDATE, DELETE
    std::int64_t integer(int column) const;
    int number(int column) const { return static_cast<int>(integer(column)); }
    std::string text(int column) const;

private:
    sqlite3* db_;
    sqlite3_stmt* stmt_ = nullptr;
    int next_ = 1;                     // position of the next "?" to fill
};

class Database {
public:
    explicit Database(const std::string& path);   // ":memory:" for tests
    ~Database();
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    Statement prepare(const std::string& sql) { return Statement(db_, sql); }
    void execute(const std::string& sql);
    int lastId() const;
    std::int64_t scalar(const std::string& sql);  // first column of first row

private:
    sqlite3* db_ = nullptr;
    void createTables();
};

// All-or-nothing changes: if commit() is not reached (an exception was
// thrown), the destructor undoes everything.
class Transaction {
public:
    explicit Transaction(Database& db) : db_(db) { db_.execute("BEGIN IMMEDIATE"); }
    ~Transaction() { if (!done_) { try { db_.execute("ROLLBACK"); } catch (...) {} } }
    void commit() { db_.execute("COMMIT"); done_ = true; }
private:
    Database& db_;
    bool done_ = false;
};
