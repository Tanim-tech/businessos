#include "ui/BarChart.h"
#include <QLocale>
#include <QPainter>
#include <algorithm>

BarChart::BarChart(const QString& title) : title_(title) { setMinimumHeight(210); }

void BarChart::setBars(std::vector<Bar> bars) {
    bars_ = std::move(bars);
    update();   // ask Qt to repaint
}

void BarChart::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QColor("#d9dee7"));
    p.setBrush(Qt::white);
    p.drawRoundedRect(rect().adjusted(0, 0, -1, -1), 8, 8);
    p.setPen(QColor("#111827"));
    p.drawText(14, 22, title_);

    qint64 top = 0;
    for (const Bar& b : bars_) top = std::max(top, b.value);
    if (top <= 0) {
        p.setPen(QColor("#6b7280"));
        p.drawText(rect(), Qt::AlignCenter, "No data yet");
        return;
    }
    p.setPen(QColor("#6b7280"));
    p.drawText(QRect(0, 8, width() - 14, 18), Qt::AlignRight, "highest: " + QLocale(QLocale::English).toString(top / 100));

    const int left = 14, base = height() - 28, space = base - 40;
    const double slot = double(width() - 2 * left) / bars_.size();
    QFont small = p.font();
    small.setPixelSize(11);
    p.setFont(small);
    for (std::size_t i = 0; i < bars_.size(); ++i) {
        const int h = static_cast<int>(space * std::max<qint64>(0, bars_[i].value) / top);
        const double x = left + i * slot;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#2f5da8"));
        p.drawRect(QRectF(x + slot * 0.18, base - h, slot * 0.64, h));
        p.setPen(QColor("#6b7280"));
        p.drawText(QRectF(x, base + 6, slot, 18), Qt::AlignCenter, bars_[i].label);
    }
}
