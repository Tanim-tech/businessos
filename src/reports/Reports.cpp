#include "reports/Reports.h"
#include "utils/Csv.h"
#include "utils/Date.h"
#include <sstream>

namespace {
std::string line(const std::string& label, Money value) {
    std::string text = label;
    text.resize(28, ' ');
    const std::string amount = money::format(value);
    return text + std::string(amount.size() < 14 ? 14 - amount.size() : 1, ' ') + amount + "\n";
}
}

namespace reports {

std::string invoice(const Sale& sale) {
    std::ostringstream out;
    out << "INVOICE #" << sale.id << "\nDate: " << sale.date << "\nCustomer: " << sale.customer << "\n"
        << std::string(42, '-') << "\n";
    for (const SaleLine& l : sale.lines)
        out << l.productName << "\n"
            << line("  " + std::to_string(l.quantity) + " x " + money::format(l.unitPrice), l.unitPrice * l.quantity);
    out << std::string(42, '-') << "\n"
        << line("Subtotal", sale.subtotal) << line("Discount", sale.discount) << line("TOTAL (BDT)", sale.total);
    return out.str();
}

std::string monthly(Business& b, const std::string& ym) {
    date::require(ym + "-01");
    const std::string from = ym + "-01", to = ym + "-31";
    const ProfitAndLoss p = b.finance.profitAndLoss(from, to);
    const CashFlow c = b.finance.cashFlow(from, to);
    std::ostringstream out;
    out << "MONTHLY BUSINESS REPORT  " << ym << "  (BDT)\n\nProfit and loss\n" << std::string(42, '-') << "\n"
        << line("Sales", p.sales) << line("Other income", p.otherIncome) << line("Cost of goods sold", p.costOfGoods)
        << line("Gross profit", p.grossProfit()) << line("Expenses", p.expenses) << line("Salaries paid", p.salaries)
        << line("Stock adjustments (loss)", p.stockLoss) << line("NET PROFIT", p.netProfit())
        << "Net margin: " << static_cast<int>(p.margin()) << "%\n\nCash flow\n" << std::string(42, '-') << "\n"
        << line("Cash in", c.in()) << line("Paid to suppliers", c.toSuppliers)
        << line("Expenses and salaries", c.expenses + c.salaries) << line("NET CASH FLOW", c.net())
        << "\nSales made: " << b.sales.history(from, to).size() << "\n";
    return out.str();
}

void salesCsv(Business& b, const std::string& path) {
    std::vector<csv::Row> rows = {{"invoice", "date", "customer", "subtotal", "discount", "total"}};
    for (const Sale& s : b.sales.history())
        rows.push_back({std::to_string(s.id), s.date, s.customer, money::format(s.subtotal),
                        money::format(s.discount), money::format(s.total)});
    csv::write(path, rows);
}

void productSalesCsv(Business& b, const std::string& today, const std::string& path) {
    std::vector<csv::Row> rows = {{"product", "units_30_days", "units_previous_30_days", "revenue", "profit"}};
    for (const ProductStats& p : b.analytics.productStats(today))
        rows.push_back({p.name, std::to_string(p.unitsSold), std::to_string(p.unitsBefore),
                        money::format(p.revenue), money::format(p.profit)});
    csv::write(path, rows);
}

void stockCsv(Business& b, const std::string& path) {
    std::vector<csv::Row> rows = {{"product", "category", "stock", "average_cost", "sale_price", "stock_value"}};
    for (const Product& p : b.inventory.list())
        rows.push_back({p.name, p.category, std::to_string(p.stock), money::format(p.costPrice),
                        money::format(p.salePrice), money::format(p.stockValue())});
    csv::write(path, rows);
}

}  // namespace reports
