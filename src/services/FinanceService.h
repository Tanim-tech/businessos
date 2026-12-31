#pragma once
#include "database/Database.h"
#include "utils/Money.h"
#include <vector>

struct Entry { int id = 0; std::string date, type, category, description; Money amount = 0; };

struct ProfitAndLoss {
    Money sales = 0, otherIncome = 0, costOfGoods = 0, expenses = 0, salaries = 0, stockLoss = 0;
    Money revenue() const { return sales + otherIncome; }
    Money grossProfit() const { return revenue() - costOfGoods; }
    Money netProfit() const { return grossProfit() - expenses - salaries - stockLoss; }
    double margin() const { return revenue() ? 100.0 * netProfit() / revenue() : 0.0; }  // percent
};

struct CashFlow {
    Money fromSales = 0, fromOther = 0, toSuppliers = 0, expenses = 0, salaries = 0;
    Money in() const { return fromSales + fromOther; }
    Money out() const { return toSuppliers + expenses + salaries; }
    Money net() const { return in() - out(); }
};

// Dates are inclusive. Empty strings mean "all time".
class FinanceService {
public:
    explicit FinanceService(Database& db) : db_(db) {}
    void addEntry(const Entry& e);
    void removeEntry(int id);
    std::vector<Entry> entries(const std::string& from = "", const std::string& to = "");
    ProfitAndLoss profitAndLoss(const std::string& from = "", const std::string& to = "");
    CashFlow cashFlow(const std::string& from = "", const std::string& to = "");
private:
    Database& db_;
    Money sum(const std::string& sql, const std::string& from, const std::string& to);
};
