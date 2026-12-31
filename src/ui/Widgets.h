#pragma once
#include "utils/Money.h"
#include <QBoxLayout>
#include <QDialog>
#include <QPushButton>
#include <QStringList>
#include <QTableWidget>
#include <QWidget>
#include <functional>
#include <vector>

// Small building blocks shared by every page.
namespace ui {
inline QString q(const std::string& s) { return QString::fromStdString(s); }
inline std::string s(const QString& t) { return t.toStdString(); }
QString taka(Money value);

// Runs an action and shows a friendly message if it throws.
bool attempt(QWidget* parent, const std::function<void()>& action);
bool confirm(QWidget* parent, const QString& question);
QPushButton* button(QBoxLayout* row, const QString& text, const std::function<void()>& onClick, bool primary = false);

QTableWidget* table(const QStringList& headers);
struct Row { int id; QStringList cells; };
void fill(QTableWidget* t, const std::vector<Row>& rows);
int selectedId(QTableWidget* t);       // throws if no row is selected

// A dialog built from a list of fields.
struct Field {
    enum Type { Text, Choice };
    QString label, value;
    Type type = Text;
    std::vector<std::pair<QString, int>> options = {};   // for Choice: text and id
    bool editable = false;                               // Choice that also accepts typing
};
struct Answer { QString text; int id = 0; };
// Shows the form; "save" may throw, in which case the dialog stays open.
bool form(QWidget* parent, const QString& title, const std::vector<Field>& fields,
          const std::function<void(const std::vector<Answer>&)>& save);

void showText(QWidget* parent, const QString& title, const QString& text);   // with "Save to file"
int whole(const QString& text, const QString& label, bool allowNegative = false);
}

// Every screen is a Page. MainWindow calls refresh() when it is opened.
class Page : public QWidget {
public:
    explicit Page(const QString& title);
    virtual void refresh() = 0;
protected:
    QVBoxLayout* body_;
    QHBoxLayout* toolbar();   // a new row for buttons and filters
};
