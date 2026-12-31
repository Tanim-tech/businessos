#include "services/InventoryService.h"
#include "services/Checks.h"
#include "utils/Csv.h"
#include "utils/Date.h"
#include <algorithm>
#include <cctype>

namespace {
const char* COLUMNS = "SELECT id, name, category, cost_price, sale_price, stock, reorder_level FROM products ";

Product readProduct(const Statement& s) {
    Product p;
    p.id = s.number(0); p.name = s.text(1); p.category = s.text(2);
    p.costPrice = s.integer(3); p.salePrice = s.integer(4);
    p.stock = s.number(5); p.reorderLevel = s.number(6);
    return p;
}
std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
int wholeNumber(const std::string& text, const std::string& field) {
    if (text.empty() || text.size() > 7 || !std::all_of(text.begin(), text.end(), [](unsigned char c) { return std::isdigit(c); }))
        throw ValidationError(field + " must be a whole number.");
    return std::stoi(text);
}
}  // namespace

Product InventoryService::validated(Product p) const {
    p.name = check::text(p.name, "Product name");
    p.category = check::text(p.category, "Category");
    check::positive(p.salePrice, "Sale price");
    if (p.costPrice < 0 || p.costPrice > money::MAX) throw ValidationError("Cost price is not valid.");
    if (p.stock < 0 || p.stock > 1000000) throw ValidationError("Stock is not valid.");
    if (p.reorderLevel < 0 || p.reorderLevel > 1000000) throw ValidationError("Reorder level is not valid.");
    Statement s = db_.prepare("SELECT 1 FROM products WHERE lower(name) = lower(?) AND active = 1 AND id <> ?");
    s.bind(p.name).bind(p.id);
    if (s.step()) throw ValidationError("A product called '" + p.name + "' already exists.");
    return p;
}

int InventoryService::insert(const Product& raw, const std::string& date) {
    Product p = raw;
    p.id = 0;
    p = validated(p);
    date::require(date);
    db_.prepare("INSERT INTO products(name, category, cost_price, sale_price, stock, reorder_level) VALUES(?,?,?,?,0,?)")
        .bind(p.name).bind(p.category).bind(p.costPrice).bind(p.salePrice).bind(p.reorderLevel).run();
    const int id = db_.lastId();
    if (p.stock > 0) move(id, p.stock, "Opening stock", date, p.costPrice * p.stock, false);
    return id;
}

int InventoryService::add(const Product& p, const std::string& date) {
    Transaction t(db_);
    const int id = insert(p, date);
    t.commit();
    return id;
}

void InventoryService::update(const Product& raw) {
    find(raw.id);
    const Product p = validated(raw);
    db_.prepare("UPDATE products SET name = ?, category = ?, cost_price = ?, sale_price = ?, reorder_level = ? WHERE id = ?")
        .bind(p.name).bind(p.category).bind(p.costPrice).bind(p.salePrice).bind(p.reorderLevel).bind(p.id).run();
}

void InventoryService::remove(int productId) {
    if (find(productId).stock > 0)
        throw ValidationError("This product still has stock. Use Stock In / Out to bring it to zero first.");
    db_.prepare("UPDATE products SET active = 0 WHERE id = ?").bind(productId).run();
}

Product InventoryService::find(int productId) {
    Statement s = db_.prepare(std::string(COLUMNS) + "WHERE id = ? AND active = 1");
    s.bind(productId);
    if (!s.step()) throw ValidationError("That product no longer exists.");
    return readProduct(s);
}

std::vector<Product> InventoryService::list(const std::string& search, const std::string& category, bool lowOnly) {
    Statement s = db_.prepare(std::string(COLUMNS) + "WHERE active = 1 ORDER BY lower(name)");
    const std::string needle = lower(search);
    std::vector<Product> result;
    while (s.step()) {
        const Product p = readProduct(s);
        const bool matches = needle.empty() || lower(p.name + " " + p.category).find(needle) != std::string::npos;
        if (matches && (category.empty() || p.category == category) && (!lowOnly || p.isLowStock()))
            result.push_back(p);
    }
    return result;
}

std::vector<std::string> InventoryService::categories() {
    Statement s = db_.prepare("SELECT DISTINCT category FROM products WHERE active = 1 ORDER BY category");
    std::vector<std::string> result;
    while (s.step()) result.push_back(s.text(0));
    return result;
}

void InventoryService::move(int productId, int change, const std::string& reason, const std::string& date,
                            Money value, bool isAdjustment) {
    const Product p = find(productId);
    if (p.stock + change < 0)
        throw ValidationError("Not enough stock of " + p.name + ". Available: " + std::to_string(p.stock) + ".");
    db_.prepare("UPDATE products SET stock = stock + ? WHERE id = ?").bind(change).bind(productId).run();
    db_.prepare("INSERT INTO stock_movements(product_id, date, quantity, reason, value, is_adjustment) VALUES(?,?,?,?,?,?)")
        .bind(productId).bind(date).bind(change).bind(reason).bind(value).bind(isAdjustment ? 1 : 0).run();
}

void InventoryService::adjust(int productId, int change, const std::string& reason, const std::string& date) {
    check::quantity(change < 0 ? -change : change);
    date::require(date);
    const std::string why = check::text(reason, "Reason");
    Transaction t(db_);
    // value is signed: removing stock is negative (a loss in the profit report).
    move(productId, change, why, date, find(productId).costPrice * change, true);
    t.commit();
}

std::vector<StockMovement> InventoryService::movements(int limit) {
    Statement s = db_.prepare("SELECT m.date, p.name, m.reason, m.quantity FROM stock_movements m "
                              "JOIN products p ON p.id = m.product_id ORDER BY m.date DESC, m.id DESC LIMIT ?");
    s.bind(limit);
    std::vector<StockMovement> result;
    while (s.step()) result.push_back({s.text(0), s.text(1), s.text(2), s.number(3)});
    return result;
}

Money InventoryService::valuation() {
    return db_.scalar("SELECT COALESCE(SUM(stock * cost_price), 0) FROM products WHERE active = 1");
}

// Expected header: name,category,cost_price,sale_price,stock,reorder_level
int InventoryService::importCsv(const std::string& path, const std::string& date) {
    const std::vector<csv::Row> rows = csv::read(path);
    const csv::Row header = {"name", "category", "cost_price", "sale_price", "stock", "reorder_level"};
    if (rows.empty() || rows[0] != header)
        throw ValidationError("The first line must be: name,category,cost_price,sale_price,stock,reorder_level");

    Transaction t(db_);   // either every row is imported or none is
    int added = 0;
    for (std::size_t i = 1; i < rows.size(); ++i) {
        const csv::Row& r = rows[i];
        if (r.size() == 1 && r[0].empty()) continue;   // blank line
        try {
            if (r.size() != header.size()) throw ValidationError("expected 6 columns.");
            Product p;
            p.name = r[0]; p.category = r[1];
            p.costPrice = money::parse(r[2]); p.salePrice = money::parse(r[3]);
            p.stock = wholeNumber(r[4], "stock"); p.reorderLevel = wholeNumber(r[5], "reorder_level");
            insert(p, date);
            ++added;
        } catch (const ValidationError& e) {
            throw ValidationError("Line " + std::to_string(i + 1) + ": " + e.what() + " Nothing was imported.");
        }
    }
    t.commit();
    return added;
}
