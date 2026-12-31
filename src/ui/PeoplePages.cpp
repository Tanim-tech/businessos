// Customers, Suppliers and Employees pages.
#include "reports/Reports.h"
#include "ui/Pages.h"
#include "utils/Date.h"
#include "utils/Errors.h"
#include <QLabel>
#include <QLineEdit>
#include <QTabWidget>

using namespace ui;

namespace {
QLineEdit* searchBox(Page* page, QBoxLayout* row, const QString& hint) {
    auto* box = new QLineEdit;
    box->setPlaceholderText(hint);
    row->addWidget(box, 1);
    QObject::connect(box, &QLineEdit::textChanged, page, [page] { page->refresh(); });
    return box;
}

class CustomersPage : public Page {
public:
    explicit CustomersPage(Business& b) : Page("Customers"), b_(b) {
        auto* actions = toolbar();
        button(actions, "Add customer", [this] { edit(Customer{}); }, true);
        button(actions, "Update", [this] { edit(selected()); });
        button(actions, "Delete", [this] {
            const Customer c = selected();
            if (confirm(this, "Delete " + q(c.name) + "? Past invoices are kept.")) { b_.customers.remove(c.id); refresh(); }
        });
        button(actions, "Purchase history", [this] {
            const Customer c = selected();
            QString text = "Purchases by " + q(c.name) + "\n\n";
            const auto sales = b_.sales.history("", "", c.id);
            for (const Sale& x : sales) text += QString("%1   Invoice #%2   %3\n").arg(q(x.date)).arg(x.id).arg(taka(x.total));
            showText(this, "Purchase history", sales.empty() ? text + "No purchases yet." : text);
        });
        search_ = searchBox(this, actions, "Search name, phone or email");
        table_ = table({"Name", "Phone", "Email", "Purchases", "Total spent", "Last purchase", "Segment"});
        body_->addWidget(table_, 1);
        auto* note = new QLabel("Segments: Loyal = 5+ purchases or 10,000 spent; Regular = 2 to 4; New = 1; Inactive = none in 60 days.");
        note->setObjectName("muted");
        body_->addWidget(note);
    }
    void refresh() override {
        std::vector<Row> rows;
        for (const CustomerSummary& x : b_.customers.list(s(search_->text()), date::today()))
            rows.push_back({x.customer.id, {q(x.customer.name), q(x.customer.phone), q(x.customer.email),
                            QString::number(x.purchases), taka(x.spent), q(x.lastPurchase), q(x.segment)}});
        fill(table_, rows);
    }
private:
    Customer selected() {
        const int id = selectedId(table_);
        for (const CustomerSummary& x : b_.customers.list("", date::today()))
            if (x.customer.id == id) return x.customer;
        throw ValidationError("That customer no longer exists.");
    }
    void edit(const Customer& c) {
        form(this, c.id ? "Update customer" : "Add customer",
             {{"Name", q(c.name)}, {"Phone", q(c.phone)}, {"Email", q(c.email)}, {"Address", q(c.address)}},
             [&](const std::vector<Answer>& a) {
                 Customer next = c;
                 next.name = s(a[0].text); next.phone = s(a[1].text); next.email = s(a[2].text); next.address = s(a[3].text);
                 b_.customers.save(next);
             });
        refresh();
    }
    Business& b_;
    QLineEdit* search_;
    QTableWidget* table_;
};

class SuppliersPage : public Page {
public:
    explicit SuppliersPage(Business& b) : Page("Suppliers"), b_(b) {
        auto* actions = toolbar();
        button(actions, "Add supplier", [this] { edit(Supplier{}); }, true);
        button(actions, "Update", [this] { edit(selected().supplier); });
        button(actions, "Delete", [this] {
            const Supplier x = selected().supplier;
            if (confirm(this, "Delete " + q(x.name) + "?")) { b_.suppliers.remove(x.id); refresh(); }
        });
        button(actions, "Record purchase", [this] { purchase(selected().supplier); });
        button(actions, "Record payment", [this] {
            const SupplierSummary x = selected();
            form(this, "Pay " + q(x.supplier.name), {{"Amount", q(money::format(x.due()))}, {"Date", q(date::today())}},
                 [&](const std::vector<Answer>& a) { b_.suppliers.pay(x.supplier.id, money::parse(s(a[0].text)), s(a[1].text)); });
            refresh();
        });
        search_ = searchBox(this, actions, "Search name or phone");
        auto* tabs = new QTabWidget;
        table_ = table({"Name", "Phone", "Email", "Purchased", "Paid", "Amount due"});
        purchases_ = table({"Date", "Supplier", "Product", "Quantity", "Unit cost", "Total"});
        payments_ = table({"Date", "Supplier", "Amount"});
        tabs->addTab(table_, "Suppliers");
        tabs->addTab(purchases_, "Purchase records");
        tabs->addTab(payments_, "Payments");
        body_->addWidget(tabs, 1);
    }
    void refresh() override {
        std::vector<Row> rows;
        for (const SupplierSummary& x : b_.suppliers.list(s(search_->text())))
            rows.push_back({x.supplier.id, {q(x.supplier.name), q(x.supplier.phone), q(x.supplier.email),
                            taka(x.purchased), taka(x.paid), taka(x.due())}});
        fill(table_, rows);
        rows.clear();
        for (const Purchase& x : b_.suppliers.purchases())
            rows.push_back({0, {q(x.date), q(x.supplier), q(x.product), QString::number(x.quantity), taka(x.unitCost), taka(x.total)}});
        fill(purchases_, rows);
        rows.clear();
        for (const Payment& x : b_.suppliers.payments()) rows.push_back({0, {q(x.date), q(x.supplier), taka(x.amount)}});
        fill(payments_, rows);
    }
private:
    SupplierSummary selected() {
        const int id = selectedId(table_);
        for (const SupplierSummary& x : b_.suppliers.list())
            if (x.supplier.id == id) return x;
        throw ValidationError("That supplier no longer exists.");
    }
    void edit(const Supplier& x) {
        form(this, x.id ? "Update supplier" : "Add supplier",
             {{"Name", q(x.name)}, {"Phone", q(x.phone)}, {"Email", q(x.email)}, {"Address", q(x.address)}},
             [&](const std::vector<Answer>& a) {
                 Supplier next = x;
                 next.name = s(a[0].text); next.phone = s(a[1].text); next.email = s(a[2].text); next.address = s(a[3].text);
                 b_.suppliers.save(next);
             });
        refresh();
    }
    void purchase(const Supplier& supplier) {
        Field product{"Product", "", Field::Choice};
        for (const Product& p : b_.inventory.list()) product.options.push_back({q(p.name), p.id});
        if (product.options.empty()) throw ValidationError("Add a product first.");
        form(this, "Purchase from " + q(supplier.name), {product, {"Quantity", ""}, {"Unit cost", ""}, {"Date", q(date::today())}},
             [&](const std::vector<Answer>& a) {
                 b_.suppliers.recordPurchase(supplier.id, a[0].id, whole(a[1].text, "Quantity"), money::parse(s(a[2].text)), s(a[3].text));
             });
        refresh();
    }
    Business& b_;
    QLineEdit* search_;
    QTableWidget *table_, *purchases_, *payments_;
};

class EmployeesPage : public Page {
public:
    explicit EmployeesPage(Business& b) : Page("Employees"), b_(b) {
        auto* actions = toolbar();
        button(actions, "Add employee", [this] { Employee e; e.joined = date::today(); edit(e); }, true);
        button(actions, "Update", [this] { edit(selected()); });
        button(actions, "Delete", [this] {
            const Employee e = selected();
            if (confirm(this, "Remove " + q(e.name) + "? Salary history is kept.")) { b_.employees.remove(e.id); refresh(); }
        });
        button(actions, "Pay salary", [this] {
            const Employee e = selected();
            form(this, "Salary for " + q(e.name),
                 {{"Month", q(date::month(date::today()))}, {"Amount", q(money::format(e.monthlySalary))}, {"Paid on", q(date::today())}},
                 [&](const std::vector<Answer>& a) {
                     b_.employees.paySalary(e.id, s(a[0].text), money::parse(s(a[1].text)), s(a[2].text));
                 });
            refresh();
        });
        button(actions, "Mark attendance", [this] {
            const Employee e = selected();
            Field status{"Status", "", Field::Choice, {{"Present", 0}, {"Absent", 0}, {"Leave", 0}}};
            form(this, "Attendance for " + q(e.name), {{"Date", q(date::today())}, status},
                 [&](const std::vector<Answer>& a) { b_.employees.markAttendance(e.id, s(a[0].text), s(a[1].text)); });
            refresh();
        });
        search_ = searchBox(this, actions, "Search name or role");
        auto* tabs = new QTabWidget;
        table_ = table({"Name", "Role", "Phone", "Monthly salary", "Joined"});
        attendance_ = table({"Name", "Today", "Days present this month"});
        salaries_ = table({"Salary month", "Paid on", "Name", "Amount"});
        tabs->addTab(table_, "Employee records");
        tabs->addTab(attendance_, "Attendance");
        tabs->addTab(salaries_, "Salary records");
        body_->addWidget(tabs, 1);
    }
    void refresh() override {
        std::vector<Row> rows;
        for (const Employee& e : b_.employees.list(s(search_->text())))
            rows.push_back({e.id, {q(e.name), q(e.role), q(e.phone), taka(e.monthlySalary), q(e.joined)}});
        fill(table_, rows);
        rows.clear();
        for (const AttendanceRow& a : b_.employees.attendance(date::today()))
            rows.push_back({a.employeeId, {q(a.name), q(a.status), QString::number(a.presentThisMonth)}});
        fill(attendance_, rows);
        rows.clear();
        for (const SalaryRecord& r : b_.employees.salaries())
            rows.push_back({0, {q(r.month), q(r.paidDate), q(r.employee), taka(r.amount)}});
        fill(salaries_, rows);
    }
private:
    Employee selected() {
        const int id = selectedId(table_);
        for (const Employee& e : b_.employees.list())
            if (e.id == id) return e;
        throw ValidationError("That employee no longer exists.");
    }
    void edit(const Employee& e) {
        form(this, e.id ? "Update employee" : "Add employee",
             {{"Name", q(e.name)}, {"Role", q(e.role)}, {"Phone", q(e.phone)}, {"Email", q(e.email)},
              {"Monthly salary", e.id ? q(money::format(e.monthlySalary)) : ""}, {"Joined", q(e.joined)}},
             [&](const std::vector<Answer>& a) {
                 Employee next = e;
                 next.name = s(a[0].text); next.role = s(a[1].text); next.phone = s(a[2].text); next.email = s(a[3].text);
                 next.monthlySalary = money::parse(s(a[4].text)); next.joined = s(a[5].text);
                 b_.employees.save(next);
             });
        refresh();
    }
    Business& b_;
    QLineEdit* search_;
    QTableWidget *table_, *attendance_, *salaries_;
};
}  // namespace

Page* makeCustomers(Business& b) { return new CustomersPage(b); }
Page* makeSuppliers(Business& b) { return new SuppliersPage(b); }
Page* makeEmployees(Business& b) { return new EmployeesPage(b); }
