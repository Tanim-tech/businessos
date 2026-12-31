#include "logic/Analytics.h"
#include "utils/Date.h"
#include <algorithm>

std::vector<PeriodTotal> Analytics::dailySales(const std::string& today, int days) {
    std::vector<PeriodTotal> result;
    for (int i = days - 1; i >= 0; --i) {
        const std::string day = date::addDays(today, -i);
        result.push_back({day, finance_.profitAndLoss(day, day).sales});   // days without sales stay 0
    }
    return result;
}

std::vector<PeriodTotal> Analytics::monthlyRevenue(const std::string& today, int months) {
    std::vector<PeriodTotal> result;
    for (int i = months - 1; i >= 0; --i) {
        const std::string m = date::addMonths(date::month(today), -i);
        result.push_back({m, finance_.profitAndLoss(m + "-01", m + "-31").revenue()});
    }
    return result;
}

std::vector<ProductStats> Analytics::productStats(const std::string& today) {
    const std::string start = date::addDays(today, -29);         // 30 days including today
    const std::string before = date::addDays(today, -59);
    Statement s = db_.prepare(
        "SELECT p.id, p.name, p.stock, p.reorder_level, "
        "COALESCE(SUM(CASE WHEN s.date >= ?1 THEN i.quantity END),0), "
        "COALESCE(SUM(CASE WHEN s.date < ?1 THEN i.quantity END),0), "
        "COALESCE(SUM(CASE WHEN s.date >= ?1 THEN i.net END),0), "
        "COALESCE(SUM(CASE WHEN s.date >= ?1 THEN i.net - i.quantity * i.unit_cost END),0) "
        "FROM products p LEFT JOIN (sale_items i JOIN sales s ON s.id = i.sale_id AND s.date >= ?2 AND s.date <= ?3) "
        "ON i.product_id = p.id WHERE p.active = 1 GROUP BY p.id ORDER BY lower(p.name)");
    s.bind(start).bind(before).bind(today);
    std::vector<ProductStats> result;
    while (s.step())
        result.push_back({s.number(0), s.text(1), s.number(2), s.number(3), s.number(4), s.number(5), s.integer(6), s.integer(7)});
    return result;
}

std::vector<ProductStats> Analytics::mostProfitable(const std::string& today, std::size_t count) {
    std::vector<ProductStats> all = productStats(today);
    all.erase(std::remove_if(all.begin(), all.end(), [](const ProductStats& p) { return p.unitsSold == 0; }), all.end());
    std::stable_sort(all.begin(), all.end(), [](const ProductStats& a, const ProductStats& b) { return a.profit > b.profit; });
    if (all.size() > count) all.resize(count);
    return all;
}

std::vector<ProductStats> Analytics::leastSelling(const std::string& today, std::size_t count) {
    std::vector<ProductStats> all = productStats(today);
    std::stable_sort(all.begin(), all.end(), [](const ProductStats& a, const ProductStats& b) { return a.unitsSold < b.unitsSold; });
    if (all.size() > count) all.resize(count);
    return all;
}

std::map<std::string, Money> Analytics::expensesByCategory(const std::string& from, const std::string& to) {
    std::map<std::string, Money> totals;
    for (const Entry& e : finance_.entries(from, to))
        if (e.type == "expense") totals[e.category] += e.amount;
    const Money salaries = finance_.profitAndLoss(from, to).salaries;
    if (salaries) totals["Salaries"] += salaries;
    return totals;
}

Analytics::Growth Analytics::growth(const std::string& today) {
    const std::string thisMonth = date::month(today);
    const std::string lastMonth = date::addMonths(thisMonth, -1);
    const std::string day = today.substr(7);                     // "-25"
    std::string previousEnd = lastMonth + day;
    for (int d = 30; !date::isValid(previousEnd); --d)           // e.g. 31 March vs February
        previousEnd = lastMonth + "-" + std::to_string(d);
    Growth g;
    g.current = finance_.profitAndLoss(thisMonth + "-01", today).revenue();
    g.previous = finance_.profitAndLoss(lastMonth + "-01", previousEnd).revenue();
    g.comparable = g.previous > 0;
    if (g.comparable) g.percent = 100.0 * (g.current - g.previous) / g.previous;
    return g;
}
