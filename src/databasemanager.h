#ifndef DATABASEMANAGER_H
#define DATABASEMANAGER_H

#include <QObject>
#include <QSqlDatabase>
#include <QString>
#include <QStringList>
#include <QVariantList>

struct AuthResult {
    bool success = false;
    QString userTyp;
    QString fullName;
    QString errorMessage;
};

class DatabaseManager : public QObject
{
    Q_OBJECT

public:
    explicit DatabaseManager(QObject *parent = nullptr);
    ~DatabaseManager() override;

    bool connectFromConfig(const QString &configPath, int &outTimeoutMinutes, QString &outError);
    void disconnect();
    QSqlDatabase database() const;

    AuthResult authenticateUser(const QString &personalNr, const QString &plainPassword);
    bool changePassword(const QString &personalNr, const QString &oldPlainPw, const QString &newPlainPw, QString &outError);

    bool callProcedure(const QString &sqlCall, const QVariantList &params, QString &outError);
    QStringList fetchTableNames() const;

private:
    void ensureDefaultConfig(const QString &configPath) const;
    QSqlDatabase m_db;
};

#endif // DATABASEMANAGER_H
