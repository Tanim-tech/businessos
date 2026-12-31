#include "ui/Widgets.h"
#include "utils/Errors.h"
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <memory>

namespace ui {

QString taka(Money value) { return QString::fromUtf8("৳ ") + q(money::format(value)); }

bool attempt(QWidget* parent, const std::function<void()>& action) {
    try {
        action();
        return true;
    } catch (const std::exception& e) {
        QMessageBox::warning(parent, "BusinessOS", q(e.what()));
        return false;
    }
}

bool confirm(QWidget* parent, const QString& question) {
    return QMessageBox::question(parent, "Please confirm", question) == QMessageBox::Yes;
}

QPushButton* button(QBoxLayout* row, const QString& text, const std::function<void()>& onClick, bool primary) {
    auto* b = new QPushButton(text);
    b->setObjectName(text);
    if (primary) b->setProperty("primary", true);
    QObject::connect(b, &QPushButton::clicked, b, [b, onClick] { attempt(b->window(), onClick); });
    row->addWidget(b);
    return b;
}

QTableWidget* table(const QStringList& headers) {
    auto* t = new QTableWidget(0, static_cast<int>(headers.size()));
    t->setHorizontalHeaderLabels(headers);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setAlternatingRowColors(true);
    t->verticalHeader()->hide();
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    return t;
}

void fill(QTableWidget* t, const std::vector<Row>& rows) {
    t->clearContents();
    t->setRowCount(static_cast<int>(rows.size()));
    for (int r = 0; r < static_cast<int>(rows.size()); ++r)
        for (int c = 0; c < rows[r].cells.size(); ++c) {
            auto* item = new QTableWidgetItem(rows[r].cells[c]);
            item->setData(Qt::UserRole, rows[r].id);
            item->setToolTip(rows[r].cells[c]);
            t->setItem(r, c, item);
        }
}

int selectedId(QTableWidget* t) {
    const auto items = t->selectedItems();
    if (items.isEmpty()) throw ValidationError("Select a row in the table first.");
    return items.first()->data(Qt::UserRole).toInt();
}

bool form(QWidget* parent, const QString& title, const std::vector<Field>& fields,
          const std::function<void(const std::vector<Answer>&)>& save) {
    QDialog dialog(parent);
    dialog.setWindowTitle(title);
    dialog.setMinimumWidth(380);
    auto* layout = new QFormLayout(&dialog);
    std::vector<std::function<Answer()>> readers;

    for (const Field& f : fields) {
        QWidget* input = nullptr;
        if (f.type == Field::Choice) {
            auto* box = new QComboBox;
            for (const auto& [text, id] : f.options) box->addItem(text, id);
            box->setEditable(f.editable);
            if (f.editable) box->setCurrentText(f.value);
            else if (!f.value.isEmpty()) box->setCurrentText(f.value);
            readers.push_back([box] { return Answer{box->currentText(), box->currentData().toInt()}; });
            input = box;
        } else {
            auto* edit = new QLineEdit(f.value);
            readers.push_back([edit] { return Answer{edit->text().trimmed(), 0}; });
            input = edit;
        }
        input->setObjectName(f.label);
        layout->addRow(f.label, input);
    }

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    layout->addRow(buttons);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        std::vector<Answer> answers;
        for (const auto& read : readers) answers.push_back(read());
        if (attempt(&dialog, [&] { save(answers); })) dialog.accept();
    });
    return dialog.exec() == QDialog::Accepted;
}

void showText(QWidget* parent, const QString& title, const QString& text) {
    QDialog dialog(parent);
    dialog.setWindowTitle(title);
    dialog.resize(520, 520);
    auto* layout = new QVBoxLayout(&dialog);
    auto* view = new QPlainTextEdit(text);
    view->setReadOnly(true);
    view->setStyleSheet("font-family: 'DejaVu Sans Mono', Consolas, monospace;");
    layout->addWidget(view);
    auto* row = new QHBoxLayout;
    row->addStretch();
    button(row, "Save to file", [&] {
        const QString path = QFileDialog::getSaveFileName(&dialog, "Save", title + ".txt", "Text (*.txt)");
        if (path.isEmpty()) return;
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly) || file.write(text.toUtf8()) < 0) throw AppError("Could not save the file.");
    });
    button(row, "Close", [&] { dialog.accept(); }, true);
    layout->addLayout(row);
    dialog.exec();
}

int whole(const QString& text, const QString& label, bool allowNegative) {
    bool ok = false;
    const int value = text.toInt(&ok);
    if (!ok || (!allowNegative && value < 0)) throw ValidationError(s(label) + " must be a whole number.");
    return value;
}

}  // namespace ui

Page::Page(const QString& title) {
    body_ = new QVBoxLayout(this);
    body_->setContentsMargins(24, 20, 24, 20);
    body_->setSpacing(12);
    auto* heading = new QLabel(title);
    heading->setObjectName("heading");
    body_->addWidget(heading);
}
QHBoxLayout* Page::toolbar() {
    auto* row = new QHBoxLayout;
    body_->addLayout(row);
    return row;
}
