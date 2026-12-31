// Tests for the business logic. A tiny CHECK macro keeps them dependency free.
#include "reports/Reports.h"
#include "reports/SampleData.h"
#include "utils/Csv.h"
#include "utils/Date.h"
#include "utils/Errors.h"
#include <cstdio>
#include <functional>
#include <iostream>

static int passed = 0, failed = 0;
#define CHECK(x) do { if (x) ++passed; else { ++failed; std::cout << "FAIL line " << __LINE__ << ": " #x "\n"; } } while (0)

// True when the action is rejected with a ValidationError.
static bool rejected(const std::function<void()>& action) {
    try { action(); } catch (const ValidationError&) { return true; }
    return false;
}

static void utilities() {
    CHECK(money::parse("1250.5") == 125050);
    CHECK(money::parse("1,250.05") == 125005);
    CHECK(money::parse("0.10") + money::parse("0.20") == money::parse("0.30"));
    CHECK(money::format(125005) == "1,250.05");
    CHECK(money::format(-5) == "-0.05");
    CHECK(money::percentOf(999, 500) == 50);
    for (const char* bad : {"", "abc", "-5", "1.234", "1..2", "99999999999999"}) CHECK(rejected([&] { money::parse(bad); }));
    CHECK(date::isValid("2024-02-29"));
    CHECK(!date::isValid("2026-02-29"));
    CHECK(!date::isValid("2026-13-01"));
    CHECK(!date::isValid("26-1-1"));
    CHECK(date::addDays("2026-12-31", 1) == "2027-01-01");
    CHECK(date::daysBetween("2026-01-01", "2026-03-01") == 59);
    CHECK(date::addMonths("2026-01", -1) == "2025-12");
    const auto rows = csv::parse("a,\"b,c\",\"say \"\"hi\"\"\"\r\n1,2,3\n");
    CHECK(rows.size() == 2 && rows[0][1] == "b,c" && rows[0][2] == "say \"hi\"");
    CHECK(rejected([] { csv::parse("\"open"); }));
}

static void inventory() {
    Business b(":memory:");
    const int id = b.inventory.add({0, "Widget", "Tools", 1000, 1500, 10, 3}, "2026-12-01");
    CHECK(b.inventory.find(id).stock == 10);
    CHECK(b.inventory.valuation() == 10000);
    CHECK(rejected([&] { b.inventory.add({0, "widget", "Tools", 1, 2, 0, 0}, "2026-12-01"); }));   // duplicate name
    CHECK(rejected([&] { b.inventory.add({0, "  ", "Tools", 1, 2, 0, 0}, "2026-12-01"); }));
    CHECK(rejected([&] { b.inventory.add({0, "Free", "Tools", 1, 0, 0, 0}, "2026-12-01"); }));
    Product p = b.inventory.find(id);
    p.name = "Widget Pro"; p.salePrice = 1600;
    b.inventory.update(p);
    CHECK(b.inventory.find(id).salePrice == 1600 && b.inventory.find(id).stock == 10);
    CHECK(b.inventory.list("pro").size() == 1);
    CHECK(b.inventory.list("tool").size() == 1);       // category also searched
    CHECK(b.inventory.list("zzz").empty());
    CHECK(b.inventory.list("'; DROP TABLE products; --").empty());
    CHECK(b.inventory.list().size() == 1);
    CHECK(b.inventory.list("", "Tools").size() == 1);
    CHECK(rejected([&] { b.inventory.adjust(id, -11, "too many", "2026-12-02"); }));
    b.inventory.adjust(id, -8, "damaged", "2026-12-02");
    CHECK(b.inventory.find(id).stock == 2 && b.inventory.find(id).isLowStock());
    CHECK(b.inventory.list("", "", true).size() == 1);
    CHECK(b.finance.profitAndLoss().stockLoss == 8000);
    CHECK(rejected([&] { b.inventory.remove(id); }));   // still has stock
    b.inventory.adjust(id, -2, "cleared", "2026-12-02");
    b.inventory.remove(id);
    CHECK(b.inventory.list().empty());
    CHECK(rejected([&] { b.inventory.find(id); }));
    CHECK(b.inventory.add({0, "Widget Pro", "Tools", 1, 2, 0, 0}, "2026-12-03") > 0);   // name free again
}

static void csvImport() {
    Business b(":memory:");
    csv::write("t_import.csv", {{"name", "category", "cost_price", "sale_price", "stock", "reorder_level"},
                                {"Tea, green", "Drinks", "10.50", "12", "5", "2"}});
    CHECK(b.inventory.importCsv("t_import.csv", "2026-12-01") == 1);
    CHECK(b.inventory.list()[0].name == "Tea, green" && b.inventory.list()[0].costPrice == 1050);
    csv::write("t_bad.csv", {{"name", "category", "cost_price", "sale_price", "stock", "reorder_level"},
                             {"Good", "A", "1", "2", "1", "1"}, {"Bad", "A", "x", "2", "1", "1"}});
    CHECK(rejected([&] { b.inventory.importCsv("t_bad.csv", "2026-12-01"); }));
    CHECK(b.inventory.list().size() == 1);              // nothing half imported
    std::remove("t_import.csv");
    std::remove("t_bad.csv");
}

static void salesAndMoney() {
    Business b(":memory:");
    const int a = b.inventory.add({0, "A", "X", 600, 1000, 10, 2}, "2026-12-01");
    const int c = b.inventory.add({0, "C", "X", 100, 333, 10, 2}, "2026-12-01");
    Customer cu; cu.name = "Rahim"; cu.phone = "+880 1700-000000";
    const int customer = b.customers.save(cu);

    SaleRequest r;
    r.date = "2026-12-10"; r.customerId = customer;
    r.lines = {{a, 2}, {c, 3}};
    r.discountType = DiscountType::Percent; r.discount = 1000;          // 10%
    const Sale sale = b.sales.find(b.sales.create(r));
    CHECK(sale.subtotal == 2999);
    CHECK(sale.discount == 300);
    CHECK(sale.total == 2699);
    CHECK(sale.lines[0].net + sale.lines[1].net == sale.total);          // no lost paisa
    CHECK(b.inventory.find(a).stock == 8 && b.inventory.find(c).stock == 7);
    CHECK(reports::invoice(sale).find("26.99") != std::string::npos);

    const std::size_t before = b.sales.history().size();
    SaleRequest tooMany = r;
    tooMany.lines = {{a, 1}, {c, 8}};
    CHECK(rejected([&] { b.sales.create(tooMany); }));
    SaleRequest split = r;
    split.lines = {{a, 5}, {a, 5}};                                      // 10 wanted, 8 left
    CHECK(rejected([&] { b.sales.create(split); }));
    SaleRequest bigDiscount = r;
    bigDiscount.discountType = DiscountType::Amount; bigDiscount.discount = 1000000;
    CHECK(rejected([&] { b.sales.create(bigDiscount); }));
    SaleRequest empty = r; empty.lines.clear();
    CHECK(rejected([&] { b.sales.create(empty); }));
    CHECK(b.sales.history().size() == before && b.inventory.find(a).stock == 8);   // nothing changed

    // Supplier purchase: weighted average cost and balance.
    Supplier s; s.name = "Dhaka Traders";
    const int supplier = b.suppliers.save(s);
    b.suppliers.recordPurchase(supplier, a, 8, 800, "2026-12-11");
    CHECK(b.inventory.find(a).stock == 16 && b.inventory.find(a).costPrice == 700);
    CHECK(b.suppliers.list()[0].due() == 6400);
    CHECK(rejected([&] { b.suppliers.pay(supplier, 6401, "2026-12-11"); }));
    CHECK(rejected([&] { b.suppliers.remove(supplier); }));
    b.suppliers.pay(supplier, 4000, "2026-12-12");
    CHECK(b.suppliers.list()[0].due() == 2400);
    CHECK(b.suppliers.purchases().size() == 1 && b.suppliers.payments().size() == 1);

    Employee e; e.name = "Karim"; e.role = "Cashier"; e.monthlySalary = 500; e.joined = "2026-01-01";
    const int employee = b.employees.save(e);
    b.employees.paySalary(employee, "2026-12", 500, "2026-12-20");
    CHECK(rejected([&] { b.employees.paySalary(employee, "2026-12", 500, "2026-12-21"); }));
    b.employees.markAttendance(employee, "2026-12-20", "Present");
    b.employees.markAttendance(employee, "2026-12-20", "Leave");       // replaces, not duplicates
    CHECK(b.employees.attendance("2026-12-20")[0].status == "Leave");
    CHECK(b.employees.attendance("2026-12-20")[0].presentThisMonth == 0);
    CHECK(rejected([&] { b.employees.markAttendance(employee, "2026-12-20", "Late"); }));

    b.finance.addEntry({0, "2026-12-15", "expense", "Rent", "", 300});
    b.finance.addEntry({0, "2026-12-15", "income", "Delivery", "", 200});
    CHECK(rejected([&] { b.finance.addEntry({0, "2026-12-15", "expense", "Rent", "", 0}); }));
    const ProfitAndLoss p = b.finance.profitAndLoss("2026-12-01", "2026-12-31");
    CHECK(p.sales == 2699 && p.otherIncome == 200);
    CHECK(p.costOfGoods == 1500);                                        // 2x600 + 3x100
    CHECK(p.netProfit() == 2699 + 200 - 1500 - 300 - 500);
    const CashFlow f = b.finance.cashFlow("2026-12-01", "2026-12-31");
    CHECK(f.in() == 2899 && f.out() == 4000 + 300 + 500);
    CHECK(b.finance.profitAndLoss("2026-11-01", "2026-11-30").revenue() == 0);

    CHECK(b.customers.list("rahim", "2026-12-20")[0].purchases == 1);
    CHECK(b.customers.list("0000", "2026-12-20").size() == 1);
    CHECK(b.sales.history("", "", customer).size() == 1);
    cu.id = customer; cu.name = "Rahim Uddin";
    b.customers.save(cu);
    CHECK(b.customers.list("Uddin", "2026-12-20").size() == 1);
    b.customers.remove(customer);
    CHECK(b.customers.list("", "2026-12-20").empty());
    CHECK(b.sales.find(sale.id).customer == "Rahim Uddin");             // history kept
    Customer bad; bad.name = "Z"; bad.email = "not-an-email";
    CHECK(rejected([&] { b.customers.save(bad); }));
}

static void analyticsAndRules() {
    CHECK(CustomerService::segmentFor(0, 0, "", "2026-12-25") == "No purchases");
    CHECK(CustomerService::segmentFor(1, 100, "2026-12-01", "2026-12-25") == "New");
    CHECK(CustomerService::segmentFor(3, 100, "2026-12-01", "2026-12-25") == "Regular");
    CHECK(CustomerService::segmentFor(5, 100, "2026-12-01", "2026-12-25") == "Loyal");
    CHECK(CustomerService::segmentFor(9, 100, "2026-09-01", "2026-12-25") == "Inactive");

    Business b(":memory:");
    const int id = b.inventory.add({0, "Falling", "X", 950, 1000, 100, 2}, "2026-10-01");
    b.inventory.add({0, "Never sold", "X", 1, 2, 5, 1}, "2026-10-01");
    auto sell = [&](const std::string& day, int quantity) {
        SaleRequest r; r.date = day; r.lines = {{id, quantity}}; b.sales.create(r);
    };
    sell("2026-11-10", 40);    // previous 30 days
    sell("2026-12-10", 10);    // last 30 days
    const auto stats = b.analytics.productStats("2026-12-25");
    CHECK(stats.size() == 2);
    CHECK(stats[0].unitsSold == 10 && stats[0].unitsBefore == 40);
    CHECK(stats[0].revenue == 10000 && stats[0].profit == 500);
    CHECK(b.analytics.mostProfitable("2026-12-25").size() == 1);
    CHECK(b.analytics.leastSelling("2026-12-25")[0].name == "Never sold");
    const auto growth = b.analytics.growth("2026-12-25");
    CHECK(growth.comparable && growth.current == 10000 && growth.previous == 40000 && growth.percent == -75.0);
    CHECK(b.analytics.growth("2026-10-31").comparable == false);
    CHECK(b.analytics.dailySales("2026-12-25").size() == 14);
    CHECK(b.analytics.monthlyRevenue("2026-12-25")[5].amount == 10000);
    bool falling = false, margin = false;
    for (const Insight& i : runRules(b.analytics, "2026-12-25")) {
        falling |= i.title == "Sales of Falling are falling";
        margin |= i.title == "Thin margin on Falling";
    }
    CHECK(falling && margin);
    ProductStats low; low.stock = 2; low.reorderLevel = 10; low.unitsSold = 60;
    CHECK(suggestedOrder(low) == 26);       // 14 days x 2 per day = 28, minus 2
    low.stock = 100;
    CHECK(suggestedOrder(low) == 0);
}

static void persistenceAndSample() {
    std::remove("t_persist.db");
    Money profit = 0;
    {
        Business b("t_persist.db");
        loadSampleData(b, "2026-12-25");
        CHECK(rejected([&] { loadSampleData(b, "2026-12-25"); }));
        profit = b.finance.profitAndLoss().netProfit();
        CHECK(!b.sales.history().empty());
        CHECK(!runRules(b.analytics, "2026-12-25").empty());
        // Monthly figures must add up to the all-time figure.
        Money sum = 0;
        for (const char* m : {"2026-09", "2026-10", "2026-11", "2026-12"})
            sum += b.finance.profitAndLoss(std::string(m) + "-01", std::string(m) + "-31").netProfit();
        CHECK(sum == profit);
        // Product revenue must equal invoice totals.
        CHECK(b.db.scalar("SELECT SUM(net) FROM sale_items") == b.db.scalar("SELECT SUM(total) FROM sales"));
        reports::salesCsv(b, "t_sales.csv");
        CHECK(csv::read("t_sales.csv").size() == b.sales.history().size() + 1);
    }   // the destructor closes the database here
    Business again("t_persist.db");
    CHECK(again.finance.profitAndLoss().netProfit() == profit);
    CHECK(again.inventory.list().size() == 6);
    std::remove("t_sales.csv");
}

int main() {
    try {
        utilities(); inventory(); csvImport(); salesAndMoney(); analyticsAndRules(); persistenceAndSample();
    } catch (const std::exception& e) {
        std::cout << "Unexpected error: " << e.what() << "\n";
        return 1;
    }
    std::remove("t_persist.db");
    std::cout << passed << " checks passed, " << failed << " failed\n";
    return failed ? 1 : 0;
}
