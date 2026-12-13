#include "localdbrunner.h"
#include "mainwindow.h"
#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    const QString configPath = QCoreApplication::applicationDirPath() + "/config.ini";

    LocalDbRunner localDb;
    localDb.startFromConfig(configPath);
    localDb.seedDatabaseIfNeeded(configPath);
    MainWindow w;
    return a.exec();
}
 

