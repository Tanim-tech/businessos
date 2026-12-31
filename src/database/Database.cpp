#include "database/Database.h"
#include "utils/Errors.h"
#include <sqlite3.h>

Statement::Statement(sqlite3* db, const std::string& sql) : db_(db) {
    if (sqlite3_prepare_v2(db, sql.c_str(), -1, &stmt_, nullptr) != SQLITE_OK)
        throw DatabaseError(sqlite3_errmsg(db));
}
Statement::~Statement() { sqlite3_finalize(stmt_); }

Statement& Statement::bind(std::int64_t value) { sqlite3_bind_int64(stmt_, next_++, value); return *this; }
Statement& Statement::bind(const std::string& value) {
    sqlite3_bind_text(stmt_, next_++, value.c_str(), -1, SQLITE_TRANSIENT);
    return *this;
}
Statement& Statement::bindNull() { sqlite3_bind_null(stmt_, next_++); return *this; }

bool Statement::step() {
    const int result = sqlite3_step(stmt_);
    if (result == SQLITE_ROW) return true;
    if (result == SQLITE_DONE) return false;
    throw DatabaseError(sqlite3_errmsg(db_));
}
void Statement::run() { while (step()) {} }
std::int64_t Statement::integer(int column) const { return sqlite3_column_int64(stmt_, column); }
std::string Statement::text(int column) const {
    const unsigned char* value = sqlite3_column_text(stmt_, column);
    return value ? reinterpret_cast<const char*>(value) : "";
}

Database::Database(const std::string& path) {
    if (sqlite3_open(path.c_str(), &db_) != SQLITE_OK) {
        const std::string why = sqlite3_errmsg(db_);
        sqlite3_close(db_);
        throw DatabaseError("Could not open the database: " + why);
    }
    try {
        sqlite3_busy_timeout(db_, 3000);
        execute("PRAGMA foreign_keys = ON");
        createTables();
    } catch (...) {
        sqlite3_close(db_);
        throw;
    }
}
Database::~Database() { sqlite3_close(db_); }

void Database::execute(const std::string& sql) {
    char* message = nullptr;
    if (sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &message) != SQLITE_OK) {
        const std::string why = message ? message : "unknown database error";
        sqlite3_free(message);
        throw DatabaseError(why);
    }
}
int Database::lastId() const { return static_cast<int>(sqlite3_last_insert_rowid(db_)); }
std::int64_t Database::scalar(const std::string& sql) {
    Statement s = prepare(sql);
    return s.step() ? s.integer(0) : 0;
}

// Money columns are INTEGER paisa. "active = 0" hides a record but keeps
// its history, so old invoices never lose their product or customer.
void Database::createTables() {
    execute(R"sql(
    CREATE TABLE IF NOT EXISTS products(
        id INTEGER PRIMARY KEY, name TEXT NOT NULL, category TEXT NOT NULL,
        cost_price INTEGER NOT NULL CHECK(cost_price >= 0), sale_price INTEGER NOT NULL CHECK(sale_price >= 0),
        stock INTEGER NOT NULL DEFAULT 0 CHECK(stock >= 0), reorder_level INTEGER NOT NULL DEFAULT 0,
        active INTEGER NOT NULL DEFAULT 1);
    CREATE UNIQUE INDEX IF NOT EXISTS product_name ON products(lower(name)) WHERE active = 1;
    CREATE TABLE IF NOT EXISTS stock_movements(
        id INTEGER PRIMARY KEY, product_id INTEGER NOT NULL REFERENCES products(id),
        date TEXT NOT NULL, quantity INTEGER NOT NULL, reason TEXT NOT NULL,
        value INTEGER NOT NULL DEFAULT 0, is_adjustment INTEGER NOT NULL DEFAULT 0);
    CREATE TABLE IF NOT EXISTS customers(
        id INTEGER PRIMARY KEY, name TEXT NOT NULL, phone TEXT, email TEXT, address TEXT, active INTEGER NOT NULL DEFAULT 1);
    CREATE TABLE IF NOT EXISTS suppliers(
        id INTEGER PRIMARY KEY, name TEXT NOT NULL, phone TEXT, email TEXT, address TEXT, active INTEGER NOT NULL DEFAULT 1);
    CREATE TABLE IF NOT EXISTS employees(
        id INTEGER PRIMARY KEY, name TEXT NOT NULL, phone TEXT, email TEXT, role TEXT NOT NULL,
        monthly_salary INTEGER NOT NULL, joined TEXT NOT NULL, active INTEGER NOT NULL DEFAULT 1);
    CREATE TABLE IF NOT EXISTS sales(
        id INTEGER PRIMARY KEY, date TEXT NOT NULL, customer_id INTEGER REFERENCES customers(id),
        subtotal INTEGER NOT NULL, discount INTEGER NOT NULL, total INTEGER NOT NULL);
    CREATE TABLE IF NOT EXISTS sale_items(
        id INTEGER PRIMARY KEY, sale_id INTEGER NOT NULL REFERENCES sales(id),
        product_id INTEGER NOT NULL REFERENCES products(id), quantity INTEGER NOT NULL CHECK(quantity > 0),
        unit_price INTEGER NOT NULL, unit_cost INTEGER NOT NULL, net INTEGER NOT NULL);
    CREATE TABLE IF NOT EXISTS purchases(
        id INTEGER PRIMARY KEY, date TEXT NOT NULL, supplier_id INTEGER NOT NULL REFERENCES suppliers(id),
        product_id INTEGER NOT NULL REFERENCES products(id), quantity INTEGER NOT NULL,
        unit_cost INTEGER NOT NULL, total INTEGER NOT NULL);
    CREATE TABLE IF NOT EXISTS supplier_payments(
        id INTEGER PRIMARY KEY, date TEXT NOT NULL, supplier_id INTEGER NOT NULL REFERENCES suppliers(id),
        amount INTEGER NOT NULL CHECK(amount > 0));
    CREATE TABLE IF NOT EXISTS entries(
        id INTEGER PRIMARY KEY, date TEXT NOT NULL, type TEXT NOT NULL CHECK(type IN ('income','expense')),
        category TEXT NOT NULL, description TEXT, amount INTEGER NOT NULL CHECK(amount > 0));
    CREATE TABLE IF NOT EXISTS salaries(
        id INTEGER PRIMARY KEY, employee_id INTEGER NOT NULL REFERENCES employees(id),
        month TEXT NOT NULL, paid_date TEXT NOT NULL, amount INTEGER NOT NULL CHECK(amount > 0),
        UNIQUE(employee_id, month));
    CREATE TABLE IF NOT EXISTS attendance(
        employee_id INTEGER NOT NULL REFERENCES employees(id), date TEXT NOT NULL, status TEXT NOT NULL,
        PRIMARY KEY(employee_id, date));
    )sql");
}
