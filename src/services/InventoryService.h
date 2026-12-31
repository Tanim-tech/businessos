#pragma once
#include "database/Database.h"
#include "models/Models.h"
#include <vector>

struct StockMovement { std::string date, product, reason; int quantity = 0; };

// Everything about products and stock.
class InventoryService {
public:
    explicit InventoryService(Database& db) : db_(db) {}

    int add(const Product& p, const std::string& date);   // p.stock = opening stock
    void update(const Product& p);                        // does not change stock
    void remove(int productId);
    Product find(int productId);
    std::vector<Product> list(const std::string& search = "", const std::string& category = "", bool lowOnly = false);
    std::vector<std::string> categories();

    // Manual correction. Positive adds stock, negative removes it.
    void adjust(int productId, int change, const std::string& reason, const std::string& date);
    std::vector<StockMovement> movements(int limit = 200);
    Money valuation();
    int importCsv(const std::string& path, const std::string& date);  // returns rows added

    // Used by sales and purchases, inside their own transaction.
    void move(int productId, int change, const std::string& reason, const std::string& date,
              Money value, bool isAdjustment);

private:
    Database& db_;
    Product validated(Product p) const;
    int insert(const Product& p, const std::string& date);
};
