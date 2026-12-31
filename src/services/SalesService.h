#pragma once
#include "services/InventoryService.h"

enum class DiscountType { Amount, Percent };

struct SaleRequest {
    std::string date;
    int customerId = 0;                  // 0 = walk-in customer
    std::vector<SaleLine> lines;         // only productId and quantity are needed
    DiscountType discountType = DiscountType::Amount;
    std::int64_t discount = 0;           // paisa, or basis points for Percent
};

struct Sale {
    int id = 0;
    std::string date, customer;
    Money subtotal = 0, discount = 0, total = 0;
    int customerId = 0;
    std::vector<SaleLine> lines;
};

class SalesService {
public:
    SalesService(Database& db, InventoryService& inventory) : db_(db), inventory_(inventory) {}

    int create(const SaleRequest& request);       // returns the invoice number
    Sale find(int saleId);
    std::vector<Sale> history(const std::string& from = "", const std::string& to = "", int customerId = 0);

    // Splits a discount across lines so the parts add up exactly.
    static void spreadDiscount(std::vector<SaleLine>& lines, Money discount);

private:
    Database& db_;
    InventoryService& inventory_;
};
