#pragma once

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QTcpSocket>
#include <QThread>

class LocalDbRunner
{
public:
    ~LocalDbRunner()
    {
        stop();
    }

    void startFromConfig(const QString &configPath)
    {
        QSettings cfg(configPath, QSettings::IniFormat);
        if (!cfg.value("LocalServer/auto_start", true).toBool()) {
            return;
        }

        const QString host = cfg.value("Database/host", "127.0.0.1").toString();
        const quint16 port = static_cast<quint16>(cfg.value("Database/port", 3306).toUInt());

        if (isPortOpen(host, port)) {
            return;
        }

        const QString exePath = resolveServerExecutable(cfg.value("LocalServer/server_executable").toString());
        if (exePath.isEmpty()) {
            return;
        }

        const QString dataDir = resolveDataDir(cfg.value("LocalServer/data_dir").toString());
        if (!initializeDataDirIfNeeded(exePath, dataDir)) {
            return;
        }

        m_process.setProgram(exePath);
        m_process.setArguments({"--datadir=" + dataDir, "--port=" + QString::number(port)});
        m_process.start();

        if (m_process.waitForStarted(3000)) {
            for (int i = 0; i < 20; ++i) {
                if (isPortOpen(host, port)) {
                    break;
                }
                QThread::msleep(150);
            }
        }
    }

    void seedDatabaseIfNeeded(const QString &configPath)
    {
        QSettings cfg(configPath, QSettings::IniFormat);
        const QString host = cfg.value("Database/host", "127.0.0.1").toString();
        const QString port = cfg.value("Database/port", "3306").toString();
        const QString dbName = cfg.value("Database/name", "produktionslager").toString();
        const QString user = cfg.value("Database/user", "root").toString();
        const QString pass = cfg.value("Database/password", "").toString();

        const QString clientExe = resolveClientExecutable(cfg.value("LocalServer/server_executable").toString());
        if (clientExe.isEmpty()) {
            return;
        }

        QStringList baseArgs = {"-h", host, "-P", port, "-u", user, "--batch", "--skip-column-names"};
        if (!pass.isEmpty()) {
            baseArgs << ("-p" + pass);
        }

        QProcess checkProc;
        checkProc.start(clientExe, baseArgs + QStringList{"-e", "SELECT COUNT(*) FROM " + dbName + ".artikel;"});
        if (checkProc.waitForFinished(3000) && checkProc.exitCode() == 0) {
            if (QString::fromUtf8(checkProc.readAllStandardOutput()).trimmed().toInt() > 0) {
                return;
            }
        }

        const QString sqlPath = QCoreApplication::applicationDirPath() + "/setup_produktionslager.sql";
        QFile sqlFile(sqlPath);
        if (!sqlFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
            return;
        }

        QString sqlContent = QString::fromUtf8(sqlFile.readAll());
        if (clientExe.contains("mariadb", Qt::CaseInsensitive)) {
            sqlContent.replace("cte_max_recursion_depth", "max_recursive_iterations");
        }

        QStringList importArgs = {"-h", host, "-P", port, "-u", user};
        if (!pass.isEmpty()) {
            importArgs << ("-p" + pass);
        }

        QProcess importProc;
        importProc.start(clientExe, importArgs);
        if (importProc.waitForStarted(3000)) {
            importProc.write(sqlContent.toUtf8());
            importProc.closeWriteChannel();
            importProc.waitForFinished(30000);
        }
    }

    void stop()
    {
        if (m_process.state() == QProcess::Running) {
            m_process.terminate();
            if (!m_process.waitForFinished(3000)) {
                m_process.kill();
            }
        }
    }

private:
    QProcess m_process;

    static bool isPortOpen(const QString &host, quint16 port)
    {
        QTcpSocket socket;
        socket.connectToHost(host, port);
        return socket.waitForConnected(200);
    }

    static QString resolveServerExecutable(const QString &configuredPath)
    {
        if (!configuredPath.isEmpty() && QFileInfo::exists(configuredPath)) {
            return configuredPath;
        }

        for (const QString &binName : {"mariadbd", "mysqld"}) {
            const QString found = QStandardPaths::findExecutable(binName);
            if (!found.isEmpty()) {
                return found;
            }
        }

#ifdef Q_OS_WIN
        for (const QString &base : {"C:/Program Files", "C:/Program Files (x86)"}) {
            QDir dir(base);
            const QStringList matches = dir.entryList({"MariaDB*", "MySQL*"}, QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::Reversed);
            for (const QString &folder : matches) {
                for (const QString &exe : {"mariadbd.exe", "mysqld.exe"}) {
                    const QString candidate = base + "/" + folder + "/bin/" + exe;
                    if (QFileInfo::exists(candidate)) {
                        return candidate;
                    }
                }
            }
        }
#endif
        return {};
    }

    static QString resolveClientExecutable(const QString &configuredServerPath)
    {
        if (!configuredServerPath.isEmpty()) {
            const QDir binDir = QFileInfo(configuredServerPath).absoluteDir();
            for (const QString &name : {"mariadb.exe", "mysql.exe", "mariadb", "mysql"}) {
                if (binDir.exists(name)) {
                    return binDir.filePath(name);
                }
            }
        }

        for (const QString &binName : {"mariadb", "mysql"}) {
            const QString found = QStandardPaths::findExecutable(binName);
            if (!found.isEmpty()) {
                return found;
            }
        }

#ifdef Q_OS_WIN
        for (const QString &base : {"C:/Program Files", "C:/Program Files (x86)"}) {
            QDir dir(base);
            const QStringList matches = dir.entryList({"MariaDB*", "MySQL*"}, QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::Reversed);
            for (const QString &folder : matches) {
                for (const QString &exe : {"mariadb.exe", "mysql.exe"}) {
                    const QString candidate = base + "/" + folder + "/bin/" + exe;
                    if (QFileInfo::exists(candidate)) {
                        return candidate;
                    }
                }
            }
        }
#endif
        return {};
    }

    static QString resolveDataDir(const QString &configuredDir)
    {
        if (!configuredDir.isEmpty()) {
            return configuredDir;
        }
        if (QDir("C:/mariadb_data").exists()) {
            return "C:/mariadb_data";
        }
        return QCoreApplication::applicationDirPath() + "/mariadb_data";
    }

    static bool initializeDataDirIfNeeded(const QString &serverExe, const QString &dataDir)
    {
        QDir dir(dataDir);
        if (dir.exists() && !dir.isEmpty()) {
            return true;
        }

        const QFileInfo serverInfo(serverExe);
        const QString installTool = serverInfo.absolutePath() + "/mariadb-install-db" + (serverInfo.suffix().isEmpty() ? "" : "." + serverInfo.suffix());
        if (!QFileInfo::exists(installTool)) {
            return false;
        }

        QProcess initProc;
        initProc.start(installTool, {"--datadir=" + dataDir});
        return initProc.waitForFinished(15000) && initProc.exitCode() == 0;
    }
};
