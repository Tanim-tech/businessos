// Drives the real windows: clicks buttons and fills dialogs.
// "gui_tests --screenshots DIR" also saves a picture of each page (sample data).
#include "reports/SampleData.h"
#include "ui/MainWindow.h"
#include "utils/Date.h"
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QMessageBox>
#include <QSpinBox>
#include <QTimer>
#include <iostream>

static int failed = 0, passed = 0;
#define CHECK(x) do { if (x) ++passed; else { ++failed; std::cout << "FAIL line " << __LINE__ << ": " #x "\n"; } } while (0)

// Runs "action" on the next dialog that opens.
static void onDialog(std::function<void(QWidget*)> action, int tries = 200) {
    QTimer::singleShot(10, [action, tries] {
        if (QWidget* w = QApplication::activeModalWidget()) action(w);
        else if (tries > 0) onDialog(action, tries - 1);
    });
}
static void click(QWidget* parent, const QString& name) {
    for (QPushButton* b : parent->findChildren<QPushButton*>(name))
        if (b->isVisible()) { b->click(); return; }
    ++failed;
    std::cout << "FAIL: no button " << name.toStdString() << "\n";
}
static void type(QWidget* dialog, const QString& field, const QString& value) {
    if (auto* e = dialog->findChild<QLineEdit*>(field)) e->setText(value);
    else if (auto* c = dialog->findChild<QComboBox*>(field)) c->setCurrentText(value);
}
static void save(QWidget* dialog) { dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Save)->click(); }

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setStyle("Fusion");
    Business business(":memory:");
    MainWindow window(business);
    window.show();

    window.openPage(1);   // Inventory
    onDialog([&](QWidget* d) {
        type(d, "Name", "GUI Product"); type(d, "Category", "Test"); type(d, "Cost price", "abc");
        type(d, "Sale price", "20"); type(d, "Opening stock", "5");
        onDialog([](QWidget* warning) {          // invalid cost price shows a message
            CHECK(qobject_cast<QMessageBox*>(warning) != nullptr);
            qobject_cast<QMessageBox*>(warning)->accept();
        });
        save(d);
        CHECK(d->isVisible());                  // the form stays open for correction
        type(d, "Cost price", "12.50");
        save(d);
    });
    click(&window, "Add product");
    CHECK(business.inventory.list().size() == 1 && business.inventory.list()[0].costPrice == 1250);
    auto* products = window.findChild<QTableWidget*>("products");
    CHECK(products->rowCount() == 1);
    auto* search = window.findChild<QLineEdit*>("productSearch");
    search->setText("nothing");
    CHECK(products->rowCount() == 0);
    search->setText("gui");
    CHECK(products->rowCount() == 1);

    products->selectRow(0);
    onDialog([&](QWidget* d) { type(d, "Sale price", "25"); save(d); });
    click(&window, "Update");
    CHECK(business.inventory.list()[0].salePrice == 2500);

    window.openPage(2);   // Sales
    onDialog([&](QWidget* d) {
        d->findChild<QSpinBox*>("saleQuantity")->setValue(2);
        click(d, "Add item");
        onDialog([](QWidget* invoice) { static_cast<QDialog*>(invoice)->accept(); }, 0);
        QTimer::singleShot(50, [] { onDialog([](QWidget* invoice) { static_cast<QDialog*>(invoice)->accept(); }); });
        click(d, "Save sale");
    });
    click(&window, "New sale");
    QApplication::processEvents();
    CHECK(business.sales.history().size() == 1);
    CHECK(business.sales.history()[0].total == 5000);
    CHECK(business.inventory.list()[0].stock == 3);

    window.openPage(4);   // Customers
    onDialog([&](QWidget* d) { type(d, "Name", "GUI Customer"); save(d); });
    click(&window, "Add customer");
    CHECK(business.customers.list("", date::today()).size() == 1);

    window.openPage(5);   // Suppliers
    onDialog([&](QWidget* d) { type(d, "Name", "GUI Supplier"); save(d); });
    click(&window, "Add supplier");
    CHECK(business.suppliers.list().size() == 1);

    window.openPage(6);   // Employees
    onDialog([&](QWidget* d) { type(d, "Name", "GUI Employee"); type(d, "Role", "Cashier"); type(d, "Monthly salary", "100"); save(d); });
    click(&window, "Add employee");
    CHECK(business.employees.list().size() == 1);

    window.openPage(3);   // Finance
    onDialog([&](QWidget* d) { type(d, "Category", "Rent"); type(d, "Amount", "10"); save(d); });
    click(&window, "Add expense");
    CHECK(business.finance.entries().size() == 1);

    for (int page = 0; page < 8; ++page) window.openPage(page);

    const QStringList args = app.arguments();
    if (args.size() > 2 && args[1] == "--screenshots") {
        Business sample(":memory:");
        loadSampleData(sample, date::today());
        MainWindow shot(sample);
        shot.resize(1200, 780);
        shot.show();
        const std::vector<std::pair<int, QString>> pages = {{0, "dashboard"}, {1, "inventory"}, {2, "sales"}, {3, "finance"}, {7, "analytics"}};
        for (const auto& [index, name] : pages) {
            shot.openPage(index);
            QApplication::processEvents();
            CHECK(shot.grab().save(args[2] + "/" + name + ".png"));
        }
    }
    std::cout << passed << " GUI checks passed, " << failed << " failed\n";
    return failed ? 1 : 0;
}
