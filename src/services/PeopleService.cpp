#include "services/PeopleService.h"
#include "services/Checks.h"
#include "utils/Date.h"

namespace {
// Checks the contact fields that every Person has.
void checkPerson(Person& p) {
    p.name = check::text(p.name, p.kind() + " name");
    p.phone = check::text(p.phone, "Phone", false);
    p.email = check::text(p.email, "Email", false);
    if (p.phone.find_first_not_of("0123456789+- ()") != std::string::npos)
        throw ValidationError("Phone can only contain digits, spaces, + - ( ).");
    if (!p.email.empty()) {
        const auto at = p.email.find('@');
        if (at == std::string::npos || at == 0 || p.email.find('.', at) == std::string::npos || p.email.find(' ') != std::string::npos)
            throw ValidationError("That email address does not look right.");
    }
}
void requireActive(Database& db, const std::string& table, int id) {
    Statement s = db.prepare("SELECT 1 FROM " + table + " WHERE id = ? AND active = 1");  // table is our own text
    s.bind(id);
    if (!s.step()) throw ValidationError("That record no longer exists.");
}
std::string like(const std::string& search) { return "%" + search + "%"; }
}  // namespace

// ---------- customers ----------
int CustomerService::save(const Customer& input) {
    Customer c = input;
    checkPerson(c);
    c.address = check::text(c.address, "Address", false);
    if (c.id) requireActive(db_, "customers", c.id);
    Statement s = db_.prepare(c.id ? "UPDATE customers SET name=?, phone=?, email=?, address=? WHERE id=?"
                                   : "INSERT INTO customers(name, phone, email, address) VALUES(?,?,?,?)");
    s.bind(c.name).bind(c.phone).bind(c.email).bind(c.address);
    if (c.id) s.bind(c.id);
    s.run();
    return c.id ? c.id : db_.lastId();
}
void CustomerService::remove(int id) { db_.prepare("UPDATE customers SET active = 0 WHERE id = ?").bind(id).run(); }

std::string CustomerService::segmentFor(int purchases, Money spent, const std::string& last, const std::string& today) {
    if (purchases == 0) return "No purchases";
    if (date::daysBetween(last, today) > 60) return "Inactive";
    if (purchases >= 5 || spent >= 1000000) return "Loyal";   // 10,000.00 taka
    if (purchases >= 2) return "Regular";
    return "New";
}

std::vector<CustomerSummary> CustomerService::list(const std::string& search, const std::string& today) {
    Statement s = db_.prepare(
        "SELECT c.id, c.name, c.phone, c.email, c.address, COUNT(s.id), COALESCE(SUM(s.total),0), COALESCE(MAX(s.date),'') "
        "FROM customers c LEFT JOIN sales s ON s.customer_id = c.id "
        "WHERE c.active = 1 AND (c.name LIKE ? OR c.phone LIKE ? OR c.email LIKE ?) GROUP BY c.id ORDER BY lower(c.name)");
    s.bind(like(search)).bind(like(search)).bind(like(search));
    std::vector<CustomerSummary> result;
    while (s.step()) {
        CustomerSummary row;
        row.customer.id = s.number(0); row.customer.name = s.text(1); row.customer.phone = s.text(2);
        row.customer.email = s.text(3); row.customer.address = s.text(4);
        row.purchases = s.number(5); row.spent = s.integer(6); row.lastPurchase = s.text(7);
        row.segment = segmentFor(row.purchases, row.spent, row.lastPurchase, today);
        result.push_back(row);
    }
    return result;
}

// ---------- suppliers ----------
int SupplierService::save(const Supplier& input) {
    Supplier p = input;
    checkPerson(p);
    p.address = check::text(p.address, "Address", false);
    if (p.id) requireActive(db_, "suppliers", p.id);
    Statement s = db_.prepare(p.id ? "UPDATE suppliers SET name=?, phone=?, email=?, address=? WHERE id=?"
                                   : "INSERT INTO suppliers(name, phone, email, address) VALUES(?,?,?,?)");
    s.bind(p.name).bind(p.phone).bind(p.email).bind(p.address);
    if (p.id) s.bind(p.id);
    s.run();
    return p.id ? p.id : db_.lastId();
}

std::vector<SupplierSummary> SupplierService::list(const std::string& search) {
    Statement s = db_.prepare(
        "SELECT id, name, phone, email, address, "
        "(SELECT COALESCE(SUM(total),0) FROM purchases WHERE supplier_id = suppliers.id), "
        "(SELECT COALESCE(SUM(amount),0) FROM supplier_payments WHERE supplier_id = suppliers.id) "
        "FROM suppliers WHERE active = 1 AND (name LIKE ? OR phone LIKE ?) ORDER BY lower(name)");
    s.bind(like(search)).bind(like(search));
    std::vector<SupplierSummary> result;
    while (s.step()) {
        SupplierSummary row;
        row.supplier.id = s.number(0); row.supplier.name = s.text(1); row.supplier.phone = s.text(2);
        row.supplier.email = s.text(3); row.supplier.address = s.text(4);
        row.purchased = s.integer(5); row.paid = s.integer(6);
        result.push_back(row);
    }
    return result;
}
SupplierSummary SupplierService::summary(int id) {
    for (const SupplierSummary& row : list())
        if (row.supplier.id == id) return row;
    throw ValidationError("Choose a supplier.");
}
void SupplierService::remove(int id) {
    if (summary(id).due() > 0) throw ValidationError("You still owe this supplier money.");
    db_.prepare("UPDATE suppliers SET active = 0 WHERE id = ?").bind(id).run();
}

void SupplierService::recordPurchase(int supplierId, int productId, int quantity, Money unitCost, const std::string& date) {
    date::require(date);
    check::quantity(quantity);
    check::positive(unitCost, "Unit cost");
    summary(supplierId);
    Transaction t(db_);
    const Product p = inventory_.find(productId);
    const Money total = unitCost * quantity;
    // Weighted average cost: (old value + new value) / new quantity.
    const Money average = (p.stockValue() + total + (p.stock + quantity) / 2) / (p.stock + quantity);
    db_.prepare("INSERT INTO purchases(date, supplier_id, product_id, quantity, unit_cost, total) VALUES(?,?,?,?,?,?)")
        .bind(date).bind(supplierId).bind(productId).bind(quantity).bind(unitCost).bind(total).run();
    inventory_.move(productId, quantity, "Purchase", date, total, false);
    db_.prepare("UPDATE products SET cost_price = ? WHERE id = ?").bind(average).bind(productId).run();
    t.commit();
}

void SupplierService::pay(int supplierId, Money amount, const std::string& date) {
    date::require(date);
    check::positive(amount, "Payment");
    Transaction t(db_);
    if (amount > summary(supplierId).due())
        throw ValidationError("The payment is more than the amount due (" + money::format(summary(supplierId).due()) + ").");
    db_.prepare("INSERT INTO supplier_payments(date, supplier_id, amount) VALUES(?,?,?)")
        .bind(date).bind(supplierId).bind(amount).run();
    t.commit();
}

std::vector<Purchase> SupplierService::purchases() {
    Statement s = db_.prepare("SELECT x.date, s.name, p.name, x.quantity, x.unit_cost, x.total FROM purchases x "
                              "JOIN suppliers s ON s.id = x.supplier_id JOIN products p ON p.id = x.product_id "
                              "ORDER BY x.date DESC, x.id DESC");
    std::vector<Purchase> result;
    while (s.step()) result.push_back({s.text(0), s.text(1), s.text(2), s.number(3), s.integer(4), s.integer(5)});
    return result;
}
std::vector<Payment> SupplierService::payments() {
    Statement s = db_.prepare("SELECT x.date, s.name, x.amount FROM supplier_payments x "
                              "JOIN suppliers s ON s.id = x.supplier_id ORDER BY x.date DESC, x.id DESC");
    std::vector<Payment> result;
    while (s.step()) result.push_back({s.text(0), s.text(1), s.integer(2)});
    return result;
}

// ---------- employees ----------
int EmployeeService::save(const Employee& input) {
    Employee e = input;
    checkPerson(e);
    e.role = check::text(e.role, "Role");
    check::positive(e.monthlySalary, "Monthly salary");
    date::require(e.joined);
    if (e.id) requireActive(db_, "employees", e.id);
    Statement s = db_.prepare(e.id ? "UPDATE employees SET name=?, phone=?, email=?, role=?, monthly_salary=?, joined=? WHERE id=?"
                                   : "INSERT INTO employees(name, phone, email, role, monthly_salary, joined) VALUES(?,?,?,?,?,?)");
    s.bind(e.name).bind(e.phone).bind(e.email).bind(e.role).bind(e.monthlySalary).bind(e.joined);
    if (e.id) s.bind(e.id);
    s.run();
    return e.id ? e.id : db_.lastId();
}
void EmployeeService::remove(int id) { db_.prepare("UPDATE employees SET active = 0 WHERE id = ?").bind(id).run(); }

std::vector<Employee> EmployeeService::list(const std::string& search) {
    Statement s = db_.prepare("SELECT id, name, phone, email, role, monthly_salary, joined FROM employees "
                              "WHERE active = 1 AND (name LIKE ? OR role LIKE ?) ORDER BY lower(name)");
    s.bind(like(search)).bind(like(search));
    std::vector<Employee> result;
    while (s.step()) {
        Employee e;
        e.id = s.number(0); e.name = s.text(1); e.phone = s.text(2); e.email = s.text(3);
        e.role = s.text(4); e.monthlySalary = s.integer(5); e.joined = s.text(6);
        result.push_back(e);
    }
    return result;
}

void EmployeeService::paySalary(int employeeId, const std::string& month, Money amount, const std::string& paidDate) {
    requireActive(db_, "employees", employeeId);
    date::require(month + "-01");
    date::require(paidDate);
    check::positive(amount, "Salary");
    Statement exists = db_.prepare("SELECT 1 FROM salaries WHERE employee_id = ? AND month = ?");
    exists.bind(employeeId).bind(month);
    if (exists.step()) throw ValidationError("Salary for " + month + " is already recorded.");
    db_.prepare("INSERT INTO salaries(employee_id, month, paid_date, amount) VALUES(?,?,?,?)")
        .bind(employeeId).bind(month).bind(paidDate).bind(amount).run();
}

std::vector<SalaryRecord> EmployeeService::salaries() {
    Statement s = db_.prepare("SELECT x.month, x.paid_date, e.name, x.amount FROM salaries x "
                              "JOIN employees e ON e.id = x.employee_id ORDER BY x.month DESC, e.name");
    std::vector<SalaryRecord> result;
    while (s.step()) result.push_back({s.text(0), s.text(1), s.text(2), s.integer(3)});
    return result;
}

void EmployeeService::markAttendance(int employeeId, const std::string& date, const std::string& status) {
    requireActive(db_, "employees", employeeId);
    date::require(date);
    if (status != "Present" && status != "Absent" && status != "Leave")
        throw ValidationError("Status must be Present, Absent or Leave.");
    db_.prepare("INSERT OR REPLACE INTO attendance(employee_id, date, status) VALUES(?,?,?)")
        .bind(employeeId).bind(date).bind(status).run();
}

std::vector<AttendanceRow> EmployeeService::attendance(const std::string& day) {
    date::require(day);
    Statement s = db_.prepare(
        "SELECT e.id, e.name, COALESCE(a.status, 'Not marked'), "
        "(SELECT COUNT(*) FROM attendance m WHERE m.employee_id = e.id AND m.status = 'Present' AND substr(m.date,1,7) = ?) "
        "FROM employees e LEFT JOIN attendance a ON a.employee_id = e.id AND a.date = ? WHERE e.active = 1 ORDER BY lower(e.name)");
    s.bind(date::month(day)).bind(day);
    std::vector<AttendanceRow> result;
    while (s.step()) result.push_back({s.number(0), s.text(1), s.text(2), s.number(3)});
    return result;
}
