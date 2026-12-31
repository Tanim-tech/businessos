#pragma once
#include "logic/Analytics.h"
#include <memory>

// Recommendations are fixed if-then rules and simple statistics.
// This is NOT artificial intelligence or machine learning.

struct Insight { std::string severity, title, detail; };   // severity: High, Medium, Info

// Polymorphism: every rule has the same interface, so new rules can be
// added without changing the code that runs them.
class Rule {
public:
    virtual ~Rule() = default;
    virtual void check(Analytics& analytics, const std::string& today, std::vector<Insight>& out) const = 0;
};

class ReplenishmentRule : public Rule { public: void check(Analytics&, const std::string&, std::vector<Insight>&) const override; };
class DecliningSalesRule : public Rule { public: void check(Analytics&, const std::string&, std::vector<Insight>&) const override; };
class LowMarginRule : public Rule { public: void check(Analytics&, const std::string&, std::vector<Insight>&) const override; };
class HighExpenseRule : public Rule { public: void check(Analytics&, const std::string&, std::vector<Insight>&) const override; };
class ProfitRule : public Rule { public: void check(Analytics&, const std::string&, std::vector<Insight>&) const override; };

// How many units to order: enough for 14 days or twice the reorder level.
int suggestedOrder(const ProductStats& p);
std::vector<Insight> runRules(Analytics& analytics, const std::string& today);
