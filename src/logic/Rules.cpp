#include "logic/Rules.h"
#include "utils/Date.h"
#include <algorithm>
#include <cmath>

namespace {
std::string percent(double value) { return std::to_string(static_cast<int>(std::lround(value))) + "%"; }
}

int suggestedOrder(const ProductStats& p) {
    const double perDay = p.averagePerDay();
    const bool low = p.stock <= p.reorderLevel;
    const bool runsOutSoon = perDay > 0 && p.stock / perDay < 7;   // under a week of stock
    if (!low && !runsOutSoon) return 0;
    const int forTwoWeeks = static_cast<int>(std::ceil(perDay * 14));
    return std::max(0, std::max(forTwoWeeks, p.reorderLevel * 2) - p.stock);
}

void ReplenishmentRule::check(Analytics& a, const std::string& today, std::vector<Insight>& out) const {
    for (const ProductStats& p : a.productStats(today)) {
        const int order = suggestedOrder(p);
        if (order == 0) continue;
        out.push_back({p.stock == 0 ? "High" : "Medium", "Restock " + p.name,
                       std::to_string(p.stock) + " left, " + std::to_string(p.unitsSold) +
                       " sold in 30 days. Suggested order: " + std::to_string(order) + " units."});
    }
}

void DecliningSalesRule::check(Analytics& a, const std::string& today, std::vector<Insight>& out) const {
    for (const ProductStats& p : a.productStats(today)) {
        if (p.unitsBefore < 5) continue;                         // too little data to judge
        const double drop = 100.0 * (p.unitsBefore - p.unitsSold) / p.unitsBefore;
        if (drop >= 30)
            out.push_back({"Medium", "Sales of " + p.name + " are falling",
                           std::to_string(p.unitsBefore) + " units in the previous 30 days, " +
                           std::to_string(p.unitsSold) + " in the last 30 (down " + percent(drop) + ")."});
    }
}

void LowMarginRule::check(Analytics& a, const std::string& today, std::vector<Insight>& out) const {
    for (const ProductStats& p : a.productStats(today))
        if (p.unitsSold > 0 && p.margin() < 10)
            out.push_back({"Medium", "Thin margin on " + p.name,
                           "Margin over 30 days is " + percent(p.margin()) + ". Check the price or supplier cost."});
}

void HighExpenseRule::check(Analytics& a, const std::string& today, std::vector<Insight>& out) const {
    const auto totals = a.expensesByCategory(date::addDays(today, -29), today);
    Money all = 0;
    for (const auto& [name, amount] : totals) all += amount;
    for (const auto& [name, amount] : totals)
        if (totals.size() > 1 && amount * 100 >= all * 40)
            out.push_back({"Info", name + " is your largest cost",
                           percent(100.0 * amount / all) + " of spending in the last 30 days (" + money::format(amount) + ")."});
}

void ProfitRule::check(Analytics& a, const std::string& today, std::vector<Insight>& out) const {
    const ProfitAndLoss month = a.finance().profitAndLoss(date::month(today) + "-01", today);
    if (month.netProfit() < 0)
        out.push_back({"High", "This month is running at a loss",
                       "Net result so far: " + money::format(month.netProfit()) + "."});
    const Analytics::Growth g = a.growth(today);
    if (g.comparable && std::fabs(g.percent) >= 10)
        out.push_back({g.percent < 0 ? "Medium" : "Info", g.percent < 0 ? "Revenue is down" : "Revenue is up",
                       percent(std::fabs(g.percent)) + (g.percent < 0 ? " lower" : " higher") +
                       " than the same days last month."});
}

std::vector<Insight> runRules(Analytics& analytics, const std::string& today) {
    std::vector<std::unique_ptr<Rule>> rules;
    rules.push_back(std::make_unique<ProfitRule>());
    rules.push_back(std::make_unique<ReplenishmentRule>());
    rules.push_back(std::make_unique<DecliningSalesRule>());
    rules.push_back(std::make_unique<LowMarginRule>());
    rules.push_back(std::make_unique<HighExpenseRule>());

    std::vector<Insight> insights;
    for (const auto& rule : rules) rule->check(analytics, today, insights);
    auto rank = [](const Insight& i) { return i.severity == "High" ? 0 : i.severity == "Medium" ? 1 : 2; };
    std::stable_sort(insights.begin(), insights.end(),
                     [&](const Insight& a, const Insight& b) { return rank(a) < rank(b); });
    return insights;
}
