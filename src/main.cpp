#include "ui/MainWindow.h"
#include <QApplication>
#include <QDir>
#include <QMessageBox>
#include <QStandardPaths>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("BusinessOS");
    QApplication::setStyle("Fusion");   // looks the same on Windows and Linux
    try {
        // The database lives in the user's own data folder, or at the path given.
        QString path;
        if (argc > 1) {
            path = app.arguments().at(1);
        } else {
            const QString folder = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
            QDir().mkpath(folder);
            path = folder + "/businessos.db";
        }
        Business business(path.toStdString());
        MainWindow window(business);
        window.show();
        return app.exec();
    } catch (const std::exception& e) {
        QMessageBox::critical(nullptr, "BusinessOS could not start", e.what());
        return 1;
    }
}
