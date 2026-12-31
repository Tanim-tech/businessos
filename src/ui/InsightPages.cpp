// Dashboard and Analytics: read-only pages that summarise the data.
#include "reports/Reports.h"
#include "ui/BarChart.h"
#include "ui/Pages.h"
#include "utils/Date.h"
#include <QFileDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QScrollArea>
#include <QTabWidget>
#include <map>

using namespace ui;

namespace {
QString summaryText(const Analytics::Growth& g, const ProfitAndLoss& p) {
    QString text = QString("This month: revenue %1, net profit %2 (margin %3%).")
                       .arg(taka(p.revenue()), taka(p.netProfit())).arg(p.margin(), 0, 'f', 1);
    if (g.comparable) text += QString(" Revenue is %1% %2 the same days last month.")
                          .arg(qAbs(g.percent), 0, 'f', 1).arg(g.percent >= 0 ? "above" : "below");
    else text += " There is not enough earlier data to measure growth.";
    return text;
}

class Dashboard : public Page {
public:
    explicit Dashboard(Business& b) : Page("Dashboard"), b_(b) {
        auto* grid = new QGridLayout;
        const QStringList names = {"Total Revenue", "Total Expenses", "Net Profit", "Total Products", "Low Stock Products", "Total Customers"};
        for (int i = 0; i < names.size(); ++i) {
            auto* card = new QFrame;
            card->setObjectName("card");
            auto* box = new QVBoxLayout(card);
            auto* title = new QLabel(names[i]);
            title->setObjectName("muted");
            auto* value = new QLabel;
            value->setObjectName("figure");
            box->addWidget(title);
            box->addWidget(value);
            values_[names[i]] = value;
            grid->addWidget(card, i / 3, i % 3);
        }
        body_->addLayout(grid);
        auto* note = new QLabel("All time. Expenses include cost of goods sold, salaries and stock losses.");
        note->setObjectName("muted");
        body_->addWidget(note);
        summary_ = new QLabel;
        summary_->setWordWrap(true);
        body_->addWidget(summary_);
        chart_ = new BarChart("Sales, last 14 days");
        body_->addWidget(chart_);
        body_->addWidget(new QLabel("Recent transactions"));
        recent_ = table({"Date", "Type", "Detail", "Amount"});
        body_->addWidget(recent_, 1);
    }
    void refresh() override {
        const std::string today = date::today();
        const ProfitAndLoss all = b_.finance.profitAndLoss();
        values_["Total Revenue"]->setText(taka(all.revenue()));
        values_["Total Expenses"]->setText(taka(all.revenue() - all.netProfit()));
        values_["Net Profit"]->setText(taka(all.netProfit()));
        values_["Total Products"]->setText(QString::number(b_.inventory.list().size()));
        values_["Low Stock Products"]->setText(QString::number(b_.inventory.list("", "", true).size()));
        values_["Total Customers"]->setText(QString::number(b_.customers.list("", today).size()));
        summary_->setText(summaryText(b_.analytics.growth(today),
                                      b_.finance.profitAndLoss(date::month(today) + "-01", today)));
        std::vector<BarChart::Bar> bars;
        for (const PeriodTotal& d : b_.analytics.dailySales(today)) bars.push_back({q(d.period.substr(8)), d.amount});
        chart_->setBars(bars);

        // Sales and other money entries, newest first (multimap keeps them sorted by date).
        std::multimap<std::string, QStringList, std::greater<>> recent;
        for (const Sale& s : b_.sales.history(date::addDays(today, -30)))
            recent.insert({s.date, {q(s.date), "Sale", QString("Invoice #%1, %2").arg(s.id).arg(q(s.customer)), taka(s.total)}});
        for (const Entry& e : b_.finance.entries(date::addDays(today, -30)))
            recent.insert({e.date, {q(e.date), e.type == "income" ? "Income" : "Expense", q(e.category), taka(e.amount)}});
        std::vector<Row> rows;
        for (const auto& [day, cells] : recent) { if (rows.size() == 10) break; rows.push_back({0, cells}); }
        fill(recent_, rows);
    }
private:
    Business& b_;
    std::map<QString, QLabel*> values_;
    QLabel* summary_;
    BarChart* chart_;
    QTableWidget* recent_;
};

class AnalyticsPage : public Page {
public:
    explicit AnalyticsPage(Business& b) : Page("Business Analytics"), b_(b) {
        auto* row = toolbar();
        row->addWidget(new QLabel("Month (YYYY-MM)"));
        month_ = new QLineEdit(q(date::month(date::today())));
        month_->setMaximumWidth(110);
        row->addWidget(month_);
        button(row, "Monthly report", [this] {
            showText(this, "Report " + month_->text(), q(reports::monthly(b_, s(month_->text()))));
        }, true);
        button(row, "Export product sales", [this] {
            const QString path = QFileDialog::getSaveFileName(this, "Export", "product_sales.csv", "CSV (*.csv)");
            if (!path.isEmpty()) reports::productSalesCsv(b_, date::today(), s(path));
        });
        row->addStretch();

        auto* tabs = new QTabWidget;
        auto* trends = new QWidget;
        auto* layout = new QVBoxLayout(trends);
        daily_ = new BarChart("Daily sales, last 14 days");
        monthly_ = new BarChart("Monthly revenue, last 6 months");
        expenses_ = new BarChart("Spending by category, last 30 days");
        layout->addWidget(daily_);
        layout->addWidget(monthly_);
        layout->addWidget(expenses_);
        auto* scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setWidget(trends);
        best_ = table({"Product", "Units (30 days)", "Revenue", "Profit", "Margin"});
        least_ = table({"Product", "Units (30 days)", "Previous 30 days", "In stock"});
        advice_ = table({"Priority", "Finding", "Why"});
        advice_->setWordWrap(true);
        tabs->addTab(advice_, "Recommendations");
        tabs->addTab(scroll, "Trends");
        tabs->addTab(best_, "Most profitable");
        tabs->addTab(least_, "Least selling");
        body_->addWidget(tabs, 1);
        auto* note = new QLabel("Recommendations come from fixed rules and simple statistics, not AI.");
        note->setObjectName("muted");
        body_->addWidget(note);
    }
    void refresh() override {
        const std::string today = date::today();
        std::vector<BarChart::Bar> bars;
        for (const PeriodTotal& d : b_.analytics.dailySales(today)) bars.push_back({q(d.period.substr(8)), d.amount});
        daily_->setBars(bars);
        bars.clear();
        for (const PeriodTotal& m : b_.analytics.monthlyRevenue(today)) bars.push_back({q(m.period), m.amount});
        monthly_->setBars(bars);
        bars.clear();
        for (const auto& [name, amount] : b_.analytics.expensesByCategory(date::addDays(today, -29), today))
            bars.push_back({q(name), amount});
        expenses_->setBars(bars);

        std::vector<Row> rows;
        for (const ProductStats& p : b_.analytics.mostProfitable(today))
            rows.push_back({p.productId, {q(p.name), QString::number(p.unitsSold), taka(p.revenue), taka(p.profit),
                                          QString::number(p.margin(), 'f', 1) + "%"}});
        fill(best_, rows);
        rows.clear();
        for (const ProductStats& p : b_.analytics.leastSelling(today))
            rows.push_back({p.productId, {q(p.name), QString::number(p.unitsSold), QString::number(p.unitsBefore), QString::number(p.stock)}});
        fill(least_, rows);
        rows.clear();
        for (const Insight& i : runRules(b_.analytics, today))
            rows.push_back({0, {q(i.severity), q(i.title), q(i.detail)}});
        fill(advice_, rows);
        advice_->setColumnWidth(0, 80);
        advice_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed);
        advice_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
        advice_->resizeRowsToContents();
    }
private:
    Business& b_;
    QLineEdit* month_;
    BarChart *daily_, *monthly_, *expenses_;
    QTableWidget *best_, *least_, *advice_;
};
}  // namespace

Page* makeDashboard(Business& b) { return new Dashboard(b); }
Page* makeAnalytics(Business& b) { return new AnalyticsPage(b); }
