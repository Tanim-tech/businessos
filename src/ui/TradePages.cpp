// Inventory, Sales and Finance pages.
#include "reports/Reports.h"
#include "ui/Pages.h"
#include "utils/Date.h"
#include "utils/Errors.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>
#include <QTabWidget>

using namespace ui;

namespace {
Field choice(const QString& label, std::vector<std::pair<QString, int>> options, const QString& value = "", bool editable = false) {
    return {label, value, Field::Choice, std::move(options), editable};
}

class InventoryPage : public Page {
public:
    explicit InventoryPage(Business& b) : Page("Inventory"), b_(b) {
        auto* filters = toolbar();
        search_ = new QLineEdit;
        search_->setObjectName("productSearch");
        search_->setPlaceholderText("Search name or category");
        category_ = new QComboBox;
        lowOnly_ = new QCheckBox("Low stock only");
        filters->addWidget(search_, 1);
        filters->addWidget(category_);
        filters->addWidget(lowOnly_);
        QObject::connect(search_, &QLineEdit::textChanged, this, [this] { refresh(); });
        QObject::connect(category_, &QComboBox::activated, this, [this] { refresh(); });
        QObject::connect(lowOnly_, &QCheckBox::toggled, this, [this] { refresh(); });

        auto* actions = toolbar();
        button(actions, "Add product", [this] { edit(Product{}); }, true);
        button(actions, "Update", [this] { edit(b_.inventory.find(selectedId(table_))); });
        button(actions, "Delete", [this] {
            const Product p = b_.inventory.find(selectedId(table_));
            if (confirm(this, "Delete " + q(p.name) + "?")) { b_.inventory.remove(p.id); refresh(); }
        });
        button(actions, "Stock In / Out", [this] {
            const Product p = b_.inventory.find(selectedId(table_));
            form(this, "Adjust stock: " + q(p.name),
                 {choice("Direction", {{"Stock In", 1}, {"Stock Out", -1}}), {"Quantity", ""}, {"Reason", ""}},
                 [&](const std::vector<Answer>& a) {
                     b_.inventory.adjust(p.id, a[0].id * whole(a[1].text, "Quantity"), s(a[2].text), date::today());
                 });
            refresh();
        });
        button(actions, "Import CSV", [this] {
            const QString path = QFileDialog::getOpenFileName(this, "Import products", "", "CSV (*.csv)");
            if (path.isEmpty()) return;
            b_.inventory.importCsv(s(path), date::today());
            refresh();
        });
        button(actions, "Export CSV", [this] {
            const QString path = QFileDialog::getSaveFileName(this, "Export stock", "stock.csv", "CSV (*.csv)");
            if (!path.isEmpty()) reports::stockCsv(b_, s(path));
        });
        actions->addStretch();

        auto* tabs = new QTabWidget;
        table_ = table({"Product", "Category", "Stock", "Reorder at", "Average cost", "Sale price", "Stock value", "Alert"});
        table_->setObjectName("products");
        movements_ = table({"Date", "Product", "Change", "Reason"});
        tabs->addTab(table_, "Products");
        tabs->addTab(movements_, "Stock movements");
        body_->addWidget(tabs, 1);
        valuation_ = new QLabel;
        body_->addWidget(valuation_);
    }
    void refresh() override {
        const QString current = category_->currentText();
        category_->clear();
        category_->addItem("All categories");
        for (const std::string& c : b_.inventory.categories()) category_->addItem(q(c));
        category_->setCurrentText(current.isEmpty() ? "All categories" : current);
        const std::string category = category_->currentIndex() > 0 ? s(category_->currentText()) : "";

        std::vector<Row> rows;
        for (const Product& p : b_.inventory.list(s(search_->text()), category, lowOnly_->isChecked()))
            rows.push_back({p.id, {q(p.name), q(p.category), QString::number(p.stock), QString::number(p.reorderLevel),
                                   taka(p.costPrice), taka(p.salePrice), taka(p.stockValue()), p.isLowStock() ? "LOW STOCK" : ""}});
        fill(table_, rows);
        rows.clear();
        for (const StockMovement& m : b_.inventory.movements())
            rows.push_back({0, {q(m.date), q(m.product), QString::number(m.quantity), q(m.reason)}});
        fill(movements_, rows);
        valuation_->setText("Total stock valuation at average cost: " + taka(b_.inventory.valuation()));
    }
private:
    void edit(const Product& p) {
        const bool adding = p.id == 0;
        std::vector<std::pair<QString, int>> categories;
        for (const std::string& c : b_.inventory.categories()) categories.push_back({q(c), 0});
        std::vector<Field> fields = {{"Name", q(p.name)}, choice("Category", categories, q(p.category), true),
            {"Cost price", adding ? "" : q(money::format(p.costPrice))}, {"Sale price", adding ? "" : q(money::format(p.salePrice))},
            {"Reorder level", adding ? "5" : QString::number(p.reorderLevel)}};
        if (adding) fields.push_back({"Opening stock", "0"});
        form(this, adding ? "Add product" : "Update product", fields, [&](const std::vector<Answer>& a) {
            Product next = p;
            next.name = s(a[0].text);
            next.category = s(a[1].text);
            next.costPrice = money::parse(s(a[2].text));
            next.salePrice = money::parse(s(a[3].text));
            next.reorderLevel = whole(a[4].text, "Reorder level");
            if (adding) { next.stock = whole(a[5].text, "Opening stock"); b_.inventory.add(next, date::today()); }
            else b_.inventory.update(next);
        });
        refresh();
    }
    Business& b_;
    QLineEdit* search_;
    QComboBox* category_;
    QCheckBox* lowOnly_;
    QTableWidget *table_, *movements_;
    QLabel* valuation_;
};

// The "New sale" window: build a list of items, then save it as one invoice.
int newSale(QWidget* parent, Business& b) {
    const auto products = b.inventory.list();
    if (products.empty()) throw ValidationError("Add a product first.");
    QDialog dialog(parent);
    dialog.setWindowTitle("New sale");
    dialog.resize(640, 520);
    auto* layout = new QVBoxLayout(&dialog);

    auto* customer = new QComboBox;
    customer->addItem("Walk-in customer", 0);
    for (const CustomerSummary& c : b.customers.list("", date::today())) customer->addItem(q(c.customer.name), c.customer.id);
    auto* top = new QHBoxLayout;
    top->addWidget(new QLabel("Customer"));
    top->addWidget(customer, 1);
    layout->addLayout(top);

    auto* product = new QComboBox;
    product->setObjectName("saleProduct");
    for (const Product& p : products)
        product->addItem(QString("%1  (%2 in stock, %3)").arg(q(p.name)).arg(p.stock).arg(taka(p.salePrice)), p.id);
    auto* quantity = new QSpinBox;
    quantity->setRange(1, 100000);
    quantity->setObjectName("saleQuantity");
    auto* pick = new QHBoxLayout;
    pick->addWidget(product, 1);
    pick->addWidget(quantity);
    layout->addLayout(pick);

    auto* items = table({"Product", "Quantity", "Unit price", "Line total"});
    layout->addWidget(items, 1);

    SaleRequest request;
    auto* total = new QLabel;
    total->setObjectName("figure");
    auto* discountKind = new QComboBox;
    discountKind->addItems({"Discount in taka", "Discount in percent"});
    auto* discount = new QLineEdit("0");
    discount->setObjectName("discount");

    auto readDiscount = [&] {
        request.discountType = discountKind->currentIndex() ? DiscountType::Percent : DiscountType::Amount;
        // "12.5" percent becomes 1250 basis points, the same two-decimal rule as money.
        request.discount = money::parse(discount->text().isEmpty() ? "0" : s(discount->text()));
    };
    auto redraw = [&] {
        std::vector<Row> rows;
        Money subtotal = 0;
        for (const SaleLine& l : request.lines) {
            const Product p = b.inventory.find(l.productId);
            subtotal += p.salePrice * l.quantity;
            rows.push_back({p.id, {q(p.name), QString::number(l.quantity), taka(p.salePrice), taka(p.salePrice * l.quantity)}});
        }
        fill(items, rows);
        Money off = 0;
        try {
            readDiscount();
            off = request.discountType == DiscountType::Percent
                ? money::percentOf(subtotal, static_cast<int>(std::min<Money>(request.discount, 10000))) : request.discount;
        } catch (const std::exception&) { /* shown when saving */ }
        total->setText("Total: " + taka(std::max<Money>(0, subtotal - off)));
    };

    button(pick, "Add item", [&] {
        const Product p = b.inventory.find(product->currentData().toInt());
        int already = 0;
        for (const SaleLine& l : request.lines) if (l.productId == p.id) already += l.quantity;
        if (already + quantity->value() > p.stock) throw ValidationError("Only " + std::to_string(p.stock) + " in stock.");
        SaleLine line;
        line.productId = p.id;
        line.quantity = quantity->value();
        request.lines.push_back(line);
        redraw();
    });

    auto* bottom = new QHBoxLayout;
    bottom->addWidget(discountKind);
    bottom->addWidget(discount);
    bottom->addStretch();
    bottom->addWidget(total);
    layout->addLayout(bottom);
    QObject::connect(discount, &QLineEdit::textChanged, &dialog, [&] { redraw(); });
    QObject::connect(discountKind, &QComboBox::activated, &dialog, [&] { redraw(); });

    int saleId = 0;
    auto* row = new QHBoxLayout;
    row->addStretch();
    button(row, "Remove item", [&] {
        const int id = selectedId(items);
        auto& v = request.lines;
        v.erase(std::remove_if(v.begin(), v.end(), [id](const SaleLine& l) { return l.productId == id; }), v.end());
        redraw();
    });
    button(row, "Cancel", [&] { dialog.reject(); });
    button(row, "Save sale", [&] {
        readDiscount();
        request.date = date::today();
        request.customerId = customer->currentData().toInt();
        saleId = b.sales.create(request);
        dialog.accept();
    }, true);
    layout->addLayout(row);
    redraw();
    dialog.exec();
    return saleId;
}

class SalesPage : public Page {
public:
    explicit SalesPage(Business& b) : Page("Sales & Orders"), b_(b) {
        auto* actions = toolbar();
        button(actions, "New sale", [this] {
            const int id = newSale(this, b_);
            refresh();
            if (id) showText(this, "Invoice " + QString::number(id), q(reports::invoice(b_.sales.find(id))));
        }, true);
        button(actions, "View invoice", [this] {
            const int id = selectedId(table_);
            showText(this, "Invoice " + QString::number(id), q(reports::invoice(b_.sales.find(id))));
        });
        button(actions, "Export CSV", [this] {
            const QString path = QFileDialog::getSaveFileName(this, "Export sales", "sales.csv", "CSV (*.csv)");
            if (!path.isEmpty()) reports::salesCsv(b_, s(path));
        });
        search_ = new QLineEdit;
        search_->setPlaceholderText("Filter by date, customer or invoice number");
        actions->addWidget(search_, 1);
        QObject::connect(search_, &QLineEdit::textChanged, this, [this] { refresh(); });
        auto* tabs = new QTabWidget;
        table_ = table({"Invoice", "Date", "Customer", "Subtotal", "Discount", "Total"});
        products_ = table({"Product", "Units (30 days)", "Revenue", "Profit"});
        tabs->addTab(table_, "Sales history");
        tabs->addTab(products_, "Product-wise report");
        body_->addWidget(tabs, 1);
        total_ = new QLabel;
        body_->addWidget(total_);
    }
    void refresh() override {
        std::vector<Row> rows;
        Money total = 0;
        for (const Sale& x : b_.sales.history()) {
            const QStringList cells = {"#" + QString::number(x.id), q(x.date), q(x.customer), taka(x.subtotal), taka(x.discount), taka(x.total)};
            if (!(cells[0] + " " + cells[1] + " " + cells[2]).contains(search_->text(), Qt::CaseInsensitive)) continue;
            rows.push_back({x.id, cells});
            total += x.total;
        }
        fill(table_, rows);
        total_->setText(QString("Total of %1 sales shown: %2").arg(rows.size()).arg(taka(total)));
        rows.clear();
        for (const ProductStats& p : b_.analytics.productStats(date::today()))
            rows.push_back({p.productId, {q(p.name), QString::number(p.unitsSold), taka(p.revenue), taka(p.profit)}});
        fill(products_, rows);
    }
private:
    Business& b_;
    QLineEdit* search_;
    QTableWidget *table_, *products_;
    QLabel* total_;
};

class FinancePage : public Page {
public:
    explicit FinancePage(Business& b) : Page("Financial Management"), b_(b) {
        auto* actions = toolbar();
        button(actions, "Add income", [this] { add("income"); });
        button(actions, "Add expense", [this] { add("expense"); }, true);
        button(actions, "Delete entry", [this] {
            const int id = selectedId(entries_);
            if (confirm(this, "Delete this entry?")) { b_.finance.removeEntry(id); refresh(); }
        });
        actions->addStretch();
        actions->addWidget(new QLabel("Month (YYYY-MM)"));
        month_ = new QLineEdit(q(date::month(date::today())));
        month_->setMaximumWidth(110);
        actions->addWidget(month_);
        QObject::connect(month_, &QLineEdit::editingFinished, this, [this] { attempt(this, [this] { refresh(); }); });

        auto* tabs = new QTabWidget;
        summary_ = table({"Item", "Amount"});
        entries_ = table({"Date", "Type", "Category", "Description", "Amount"});
        tabs->addTab(summary_, "Profit, loss and cash flow");
        tabs->addTab(entries_, "Income and expenses");
        body_->addWidget(tabs, 1);
        auto* note = new QLabel("Salaries and stock purchases are recorded on the Employees and Suppliers pages. "
                                "Do not add them again as expenses.");
        note->setObjectName("muted");
        note->setWordWrap(true);
        body_->addWidget(note);
    }
    void refresh() override {
        date::require(s(month_->text()) + "-01");
        const std::string from = s(month_->text()) + "-01", to = s(month_->text()) + "-31";
        const ProfitAndLoss p = b_.finance.profitAndLoss(from, to);
        const CashFlow c = b_.finance.cashFlow(from, to);
        const std::vector<std::pair<QString, Money>> lines = {
            {"Sales", p.sales}, {"Other income", p.otherIncome}, {"Cost of goods sold", p.costOfGoods}, {"Gross profit", p.grossProfit()},
            {"Expenses", p.expenses}, {"Salaries paid", p.salaries}, {"Stock adjustments (loss)", p.stockLoss}, {"NET PROFIT", p.netProfit()},
            {"Cash in", c.in()}, {"Cash out: suppliers", c.toSuppliers}, {"Cash out: expenses and salaries", c.expenses + c.salaries},
            {"NET CASH FLOW", c.net()}};
        std::vector<Row> rows;
        for (const auto& [name, value] : lines) rows.push_back({0, {name, taka(value)}});
        fill(summary_, rows);
        rows.clear();
        for (const Entry& e : b_.finance.entries(from, to))
            rows.push_back({e.id, {q(e.date), e.type == "income" ? "Income" : "Expense", q(e.category), q(e.description), taka(e.amount)}});
        fill(entries_, rows);
    }
private:
    void add(const std::string& type) {
        form(this, type == "income" ? "Add income" : "Add expense",
             {{"Date", q(date::today())}, {"Category", ""}, {"Description", ""}, {"Amount", ""}},
             [&](const std::vector<Answer>& a) {
                 b_.finance.addEntry({0, s(a[0].text), type, s(a[1].text), s(a[2].text), money::parse(s(a[3].text))});
             });
        refresh();
    }
    Business& b_;
    QLineEdit* month_;
    QTableWidget *summary_, *entries_;
};
}  // namespace

Page* makeInventory(Business& b) { return new InventoryPage(b); }
Page* makeSales(Business& b) { return new SalesPage(b); }
Page* makeFinance(Business& b) { return new FinancePage(b); }
