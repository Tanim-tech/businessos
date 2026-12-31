#pragma once
#include <QWidget>
#include <vector>

// A simple bar chart drawn with QPainter, so no chart library is needed.
class BarChart : public QWidget {
public:
    struct Bar { QString label; qint64 value = 0; };
    explicit BarChart(const QString& title);
    void setBars(std::vector<Bar> bars);
protected:
    void paintEvent(QPaintEvent*) override;
private:
    QString title_;
    std::vector<Bar> bars_;
};
