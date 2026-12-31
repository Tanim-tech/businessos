#include "services/FinanceService.h"
#include "services/Checks.h"
#include "utils/Date.h"

void FinanceService::addEntry(const Entry& e) {
    date::require(e.date);
    if (e.type != "income" && e.type != "expense") throw ValidationError("Choose income or expense.");
    check::positive(e.amount, "Amount");
    db_.prepare("INSERT INTO entries(date, type, category, description, amount) VALUES(?,?,?,?,?)")
        .bind(e.date).bind(e.type).bind(check::text(e.category, "Category"))
        .bind(check::text(e.description, "Description", false)).bind(e.amount).run();
}
void FinanceService::removeEntry(int id) { db_.prepare("DELETE FROM entries WHERE id = ?").bind(id).run(); }

std::vector<Entry> FinanceService::entries(const std::string& from, const std::string& to) {
    Statement s = db_.prepare("SELECT id, date, type, category, description, amount FROM entries "
                              "WHERE date >= ? AND date <= ? ORDER BY date DESC, id DESC");
    s.bind(from.empty() ? std::string("0000") : from).bind(to.empty() ? std::string("9999") : to);
    std::vector<Entry> result;
    while (s.step()) result.push_back({s.number(0), s.text(1), s.text(2), s.text(3), s.text(4), s.integer(5)});
    return result;
}

Money FinanceService::sum(const std::string& sql, const std::string& from, const std::string& to) {
    Statement s = db_.prepare(sql);
    s.bind(from.empty() ? std::string("0000") : from).bind(to.empty() ? std::string("9999") : to);
    return s.step() ? s.integer(0) : 0;
}

ProfitAndLoss FinanceService::profitAndLoss(const std::string& from, const std::string& to) {
    const std::string range = " date >= ? AND date <= ?";
    ProfitAndLoss r;
    r.sales = sum("SELECT COALESCE(SUM(total),0) FROM sales WHERE" + range, from, to);
    r.otherIncome = sum("SELECT COALESCE(SUM(amount),0) FROM entries WHERE type='income' AND" + range, from, to);
    r.costOfGoods = sum("SELECT COALESCE(SUM(i.quantity * i.unit_cost),0) FROM sale_items i JOIN sales s ON s.id = i.sale_id WHERE" + range, from, to);
    r.expenses = sum("SELECT COALESCE(SUM(amount),0) FROM entries WHERE type='expense' AND" + range, from, to);
    r.salaries = sum("SELECT COALESCE(SUM(amount),0) FROM salaries WHERE paid_date >= ? AND paid_date <= ?", from, to);
    r.stockLoss = -sum("SELECT COALESCE(SUM(value),0) FROM stock_movements WHERE is_adjustment = 1 AND" + range, from, to);
    return r;
}

// Cash view: sales are assumed to be paid at once; buying stock costs cash
// only when the supplier is actually paid.
CashFlow FinanceService::cashFlow(const std::string& from, const std::string& to) {
    const ProfitAndLoss p = profitAndLoss(from, to);
    CashFlow c;
    c.fromSales = p.sales; c.fromOther = p.otherIncome; c.expenses = p.expenses; c.salaries = p.salaries;
    c.toSuppliers = sum("SELECT COALESCE(SUM(amount),0) FROM supplier_payments WHERE date >= ? AND date <= ?", from, to);
    return c;
}
