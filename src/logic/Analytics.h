#pragma once
#include "database/Database.h"
#include "services/FinanceService.h"
#include <map>

struct PeriodTotal { std::string period; Money amount = 0; };
struct ProductStats {
    int productId = 0; std::string name; int stock = 0, reorderLevel = 0;
    int unitsSold = 0, unitsBefore = 0;          // last 30 days, and the 30 before
    Money revenue = 0, profit = 0;               // last 30 days
    double margin() const { return revenue ? 100.0 * profit / revenue : 0.0; }
    double averagePerDay() const { return unitsSold / 30.0; }
};

class Analytics {
public:
    Analytics(Database& db, FinanceService& finance) : db_(db), finance_(finance) {}

    std::vector<PeriodTotal> dailySales(const std::string& today, int days = 14);
    std::vector<PeriodTotal> monthlyRevenue(const std::string& today, int months = 6);
    std::vector<ProductStats> productStats(const std::string& today);
    std::vector<ProductStats> mostProfitable(const std::string& today, std::size_t count = 5);
    std::vector<ProductStats> leastSelling(const std::string& today, std::size_t count = 5);
    std::map<std::string, Money> expensesByCategory(const std::string& from, const std::string& to);

    // This month so far against the same number of days last month.
    struct Growth { Money current = 0, previous = 0; bool comparable = false; double percent = 0; };
    Growth growth(const std::string& today);

    FinanceService& finance() { return finance_; }
private:
    Database& db_;
    FinanceService& finance_;
};
