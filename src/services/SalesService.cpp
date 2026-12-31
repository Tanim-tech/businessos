#include "services/SalesService.h"
#include "services/Checks.h"
#include "utils/Date.h"
#include <map>

void SalesService::spreadDiscount(std::vector<SaleLine>& lines, Money discount) {
    Money subtotal = 0;
    for (const SaleLine& l : lines) subtotal += l.unitPrice * l.quantity;
    Money remaining = discount, remainingBase = subtotal;
    for (SaleLine& l : lines) {
        const Money gross = l.unitPrice * l.quantity;
        // This line's share of what is left. The last line takes the remainder.
        const Money share = remainingBase == 0 ? 0
            : static_cast<Money>(static_cast<long double>(remaining) * gross / remainingBase + 0.5L);
        l.net = gross - share;
        remaining -= share;
        remainingBase -= gross;
    }
}

int SalesService::create(const SaleRequest& request) {
    date::require(request.date);
    if (request.lines.empty()) throw ValidationError("Add at least one product to the sale.");

    // A map merges repeated products, so stock is checked against the total.
    std::map<int, int> wanted;
    for (const SaleLine& l : request.lines) {
        check::quantity(l.quantity);
        wanted[l.productId] += l.quantity;
    }

    Transaction t(db_);
    std::vector<SaleLine> lines;
    Money subtotal = 0;
    for (const auto& [productId, quantity] : wanted) {
        const Product p = inventory_.find(productId);
        check::quantity(quantity);
        SaleLine l;
        l.productId = productId; l.quantity = quantity;
        l.unitPrice = p.salePrice; l.unitCost = p.costPrice;
        lines.push_back(l);
        subtotal += p.salePrice * quantity;
    }

    Money discount = request.discount;
    if (request.discountType == DiscountType::Percent) {
        if (discount < 0 || discount > 10000) throw ValidationError("Discount must be between 0% and 100%.");
        discount = money::percentOf(subtotal, static_cast<int>(discount));
    }
    if (discount < 0 || discount > subtotal) throw ValidationError("Discount cannot be more than the bill.");
    spreadDiscount(lines, discount);

    Statement sale = db_.prepare("INSERT INTO sales(date, customer_id, subtotal, discount, total) VALUES(?,?,?,?,?)");
    sale.bind(request.date);
    if (request.customerId > 0) sale.bind(request.customerId); else sale.bindNull();
    sale.bind(subtotal).bind(discount).bind(subtotal - discount).run();
    const int saleId = db_.lastId();

    for (const SaleLine& l : lines) {
        db_.prepare("INSERT INTO sale_items(sale_id, product_id, quantity, unit_price, unit_cost, net) VALUES(?,?,?,?,?,?)")
            .bind(saleId).bind(l.productId).bind(l.quantity).bind(l.unitPrice).bind(l.unitCost).bind(l.net).run();
        inventory_.move(l.productId, -l.quantity, "Sale #" + std::to_string(saleId), request.date,
                        -l.unitCost * l.quantity, false);
    }
    t.commit();
    return saleId;
}

std::vector<Sale> SalesService::history(const std::string& from, const std::string& to, int customerId) {
    Statement s = db_.prepare(
        "SELECT s.id, s.date, COALESCE(c.name, 'Walk-in'), s.subtotal, s.discount, s.total, COALESCE(s.customer_id, 0) "
        "FROM sales s LEFT JOIN customers c ON c.id = s.customer_id "
        "WHERE s.date >= ? AND s.date <= ? AND (? = 0 OR s.customer_id = ?) ORDER BY s.date DESC, s.id DESC");
    s.bind(from.empty() ? std::string("0000") : from).bind(to.empty() ? std::string("9999") : to);
    s.bind(customerId).bind(customerId);
    std::vector<Sale> result;
    while (s.step()) {
        Sale sale;
        sale.id = s.number(0); sale.date = s.text(1); sale.customer = s.text(2);
        sale.subtotal = s.integer(3); sale.discount = s.integer(4); sale.total = s.integer(5);
        sale.customerId = s.number(6);
        result.push_back(sale);
    }
    return result;
}

Sale SalesService::find(int saleId) {
    for (Sale sale : history()) {
        if (sale.id != saleId) continue;
        Statement s = db_.prepare("SELECT i.product_id, i.quantity, p.name, i.unit_price, i.unit_cost, i.net "
                                  "FROM sale_items i JOIN products p ON p.id = i.product_id WHERE i.sale_id = ? ORDER BY i.id");
        s.bind(saleId);
        while (s.step())
            sale.lines.push_back({s.number(0), s.number(1), s.text(2), s.integer(3), s.integer(4), s.integer(5)});
        return sale;
    }
    throw ValidationError("Invoice #" + std::to_string(saleId) + " was not found.");
}
