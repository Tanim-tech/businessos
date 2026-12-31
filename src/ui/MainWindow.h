#pragma once
#include "ui/Pages.h"
#include <QListWidget>
#include <QMainWindow>
#include <QStackedWidget>

// Sidebar on the left, one Page per module on the right.
class MainWindow : public QMainWindow {
public:
    explicit MainWindow(Business& business);
    void openPage(int index);
private:
    Business& business_;
    QListWidget* sidebar_;
    QStackedWidget* pages_;
};
