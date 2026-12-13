#include "localdbrunner.h"
#include "mainwindow.h"
#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication::setStyle("Fusion"); // consistent rendering for the stylesheet on every OS
    QApplication a(argc, argv);
    QCoreApplication::setOrganizationName("Produktionslager");
    QCoreApplication::setApplicationName("Produktionslager");

    const QString configPath = QCoreApplication::applicationDirPath() + "/config.ini";

    LocalDbRunner localDb;
    localDb.startFromConfig(configPath);
    localDb.seedDatabaseIfNeeded(configPath);
    MainWindow w;
    return a.exec();
}
