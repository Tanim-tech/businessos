#include "reports/SampleData.h"
#include "utils/Date.h"
#include "utils/Errors.h"

bool isEmpty(Business& b) {
    return b.db.scalar("SELECT (SELECT COUNT(*) FROM products) + (SELECT COUNT(*) FROM customers) + "
                       "(SELECT COUNT(*) FROM suppliers) + (SELECT COUNT(*) FROM employees) + (SELECT COUNT(*) FROM entries)") == 0;
}

void loadSampleData(Business& b, const std::string& today) {
    if (!isEmpty(b)) throw ValidationError("Sample data can only be loaded into an empty database.");
    const std::string start = date::addDays(today, -75);

    struct Item { const char* name; const char* category; Money cost, price; int stock, reorder; };
    const Item items[] = {
        {"Sample Rice 5kg", "Grocery", 42000, 48000, 190, 20}, {"Sample Cooking Oil 2L", "Grocery", 33000, 37500, 100, 15},
        {"Sample Tea 400g", "Beverages", 19000, 24000, 115, 10}, {"Sample Soap", "Household", 3800, 5500, 168, 30},
        {"Sample Notebook", "Stationery", 4500, 7000, 105, 25}, {"Sample Pen Pack", "Stationery", 9000, 9600, 60, 10},
    };
    std::vector<int> ids;
    for (const Item& i : items) ids.push_back(b.inventory.add({0, i.name, i.category, i.cost, i.price, i.stock, i.reorder}, start));

    std::vector<int> customers;
    for (const char* name : {"Demo Customer A", "Demo Customer B", "Demo Customer C"}) {
        Customer c; c.name = name; customers.push_back(b.customers.save(c));
    }
    Supplier supplier; supplier.name = "Demo Supplier";
    const int supplierId = b.suppliers.save(supplier);
    b.suppliers.recordPurchase(supplierId, ids[3], 50, 3900, date::addDays(today, -40));
    b.suppliers.pay(supplierId, 100000, date::addDays(today, -35));

    Employee e; e.name = "Demo Employee"; e.role = "Sales Assistant"; e.monthlySalary = 200000; e.joined = start;
    const int employeeId = b.employees.save(e);
    b.employees.paySalary(employeeId, date::addMonths(date::month(today), -1), 200000, date::addDays(today, -20));
    b.employees.markAttendance(employeeId, today, "Present");

    // 60 days of sales with a repeating, predictable pattern.
    for (int day = 59; day >= 0; --day) {
        const std::string when = date::addDays(today, -day);
        SaleRequest r;
        r.date = when;
        if (day % 3 != 0) r.customerId = customers[day % 7 % 3];
        r.lines = {{ids[0], 1 + day % 3}, {ids[3], 2 + day % 4}};
        if (day % 2 == 0) r.lines.push_back({ids[1], 1});
        if (day >= 30 || day % 9 == 0) r.lines.push_back({ids[4], 3});   // notebooks decline
        if (day % 4 == 0) r.lines.push_back({ids[2], 2});
        if (day % 11 == 0) r.lines.push_back({ids[5], 1});
        if (day % 10 == 0) { r.discountType = DiscountType::Percent; r.discount = 500; }
        b.sales.create(r);
    }
    for (int m = 1; m >= 0; --m) {
        const std::string when = date::addDays(today, -30 * m - 2);
        b.finance.addEntry({0, when, "expense", "Rent", "Demo shop rent", 300000});
        b.finance.addEntry({0, when, "expense", "Utilities", "Demo electricity", 50000});
    }
}
