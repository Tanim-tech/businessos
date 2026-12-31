#include "ui/MainWindow.h"
#include "reports/SampleData.h"
#include "utils/Date.h"
#include <QHBoxLayout>
#include <QLabel>

namespace {
const char* STYLE = R"css(
* { font-size: 13px; }
QMainWindow, QStackedWidget, QDialog { background: #f5f6f8; color: #111827; }
QLabel, QCheckBox { color: #111827; }
QLabel#heading { font-size: 22px; font-weight: 600; }
QLabel#muted { color: #5b6473; }
QLabel#figure { font-size: 20px; font-weight: 600; }
QFrame#card { background: white; border: 1px solid #d9dee7; border-radius: 8px; }
QWidget#side { background: #111827; }
QLabel#brand { color: white; font-size: 18px; font-weight: 600; padding: 18px 16px; }
QListWidget#sidebar { background: #111827; color: #cbd2dd; border: 0; outline: 0; }
QListWidget#sidebar::item { padding: 11px 16px; border: 0; }
QListWidget#sidebar::item:selected { background: #2f5da8; color: white; }
QPushButton { background: white; color: #111827; border: 1px solid #c9d0db; border-radius: 6px; padding: 7px 14px; }
QPushButton:hover { border-color: #2f5da8; }
QPushButton[primary="true"] { background: #2f5da8; border-color: #2f5da8; color: white; }
QSidebar QPushButton, QWidget#side QPushButton { background: transparent; color: #cbd2dd; border-color: #374151; margin: 12px; }
QLineEdit, QComboBox, QSpinBox { background: white; color: #111827; border: 1px solid #c9d0db; border-radius: 6px; padding: 6px; }
QTableWidget { background: white; color: #111827; alternate-background-color: #f8f9fb; border: 1px solid #d9dee7; gridline-color: #edf0f4;
               selection-background-color: #dbe6f7; selection-color: #111827; }
QHeaderView::section { background: #eef1f5; color: #374151; border: 0; padding: 7px; font-weight: 600; }
)css";
}

MainWindow::MainWindow(Business& business) : business_(business) {
    setWindowTitle("BusinessOS");
    resize(1200, 780);
    setStyleSheet(STYLE);

    auto* central = new QWidget;
    auto* layout = new QHBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto* side = new QWidget;
    side->setObjectName("side");
    side->setAttribute(Qt::WA_StyledBackground);
    side->setFixedWidth(200);
    auto* sideLayout = new QVBoxLayout(side);
    sideLayout->setContentsMargins(0, 0, 0, 0);
    auto* brand = new QLabel("BusinessOS");
    brand->setObjectName("brand");
    sidebar_ = new QListWidget;
    sidebar_->setObjectName("sidebar");
    sideLayout->addWidget(brand);
    sideLayout->addWidget(sidebar_, 1);

    pages_ = new QStackedWidget;
    const std::vector<std::pair<QString, Page*>> modules = {
        {"Dashboard", makeDashboard(business)}, {"Inventory", makeInventory(business)}, {"Sales", makeSales(business)},
        {"Finance", makeFinance(business)}, {"Customers", makeCustomers(business)}, {"Suppliers", makeSuppliers(business)},
        {"Employees", makeEmployees(business)}, {"Analytics", makeAnalytics(business)}};
    for (const auto& [name, page] : modules) {
        sidebar_->addItem(name);
        pages_->addWidget(page);
    }

    ui::button(sideLayout, "Load sample data", [this] {
        if (!isEmpty(business_)) {
            ui::attempt(this, [] { throw std::runtime_error("Sample data can only be loaded into an empty database."); });
            return;
        }
        if (!ui::confirm(this, "Add made-up sample records so you can try the program?")) return;
        loadSampleData(business_, date::today());
        openPage(sidebar_->currentRow());
    });

    layout->addWidget(side);
    layout->addWidget(pages_, 1);
    setCentralWidget(central);
    QObject::connect(sidebar_, &QListWidget::currentRowChanged, this, [this](int row) { openPage(row); });
    sidebar_->setCurrentRow(0);
}

void MainWindow::openPage(int index) {
    if (index < 0) return;
    if (sidebar_->currentRow() != index) { sidebar_->setCurrentRow(index); return; }
    pages_->setCurrentIndex(index);
    ui::attempt(this, [this, index] { static_cast<Page*>(pages_->widget(index))->refresh(); });
}
