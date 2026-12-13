#include "databasemanager.h"
#include "securityhelper.h"

#include <QFile>
#include <QSettings>
#include <QSqlError>
#include <QSqlQuery>
#include <QtGlobal>

DatabaseManager::DatabaseManager(QObject *parent)
    : QObject(parent)
{
}

DatabaseManager::~DatabaseManager()
{
    disconnect();
}

void DatabaseManager::ensureDefaultConfig(const QString &configPath) const
{
    if (QFile::exists(configPath)) {
        return;
    }

    QSettings settings(configPath, QSettings::IniFormat);
    settings.beginGroup("Database");
    settings.setValue("host", "127.0.0.1");
    settings.setValue("port", 3306);
    settings.setValue("name", "produktionslager");
    settings.setValue("user", "root");
    settings.setValue("password", "");
    settings.endGroup();

    settings.beginGroup("Security");
    settings.setValue("session_timeout_minutes", 15);
    settings.endGroup();
    settings.sync();
}

bool DatabaseManager::connectFromConfig(const QString &configPath, int &outTimeoutMinutes, QString &outError)
{
    ensureDefaultConfig(configPath);
    QSettings config(configPath, QSettings::IniFormat);

    outTimeoutMinutes = qMax(1, config.value("Security/session_timeout_minutes", 15).toInt());

    if (QSqlDatabase::contains("LagermanagerConnection")) {
        m_db = QSqlDatabase::database("LagermanagerConnection");
    } else {
        m_db = QSqlDatabase::addDatabase("QMYSQL", "LagermanagerConnection");
    }

    m_db.setHostName(config.value("Database/host", "127.0.0.1").toString());
    m_db.setPort(config.value("Database/port", 3306).toInt());
    m_db.setDatabaseName(config.value("Database/name", "produktionslager").toString());
    m_db.setUserName(config.value("Database/user", "root").toString());
    m_db.setPassword(config.value("Database/password", "").toString());

    if (!m_db.open()) {
        outError = m_db.lastError().text();
        return false;
    }
    return true;
}

void DatabaseManager::disconnect()
{
    if (m_db.isOpen()) {
        m_db.close();
    }
}

QSqlDatabase DatabaseManager::database() const
{
    return m_db;
}

AuthResult DatabaseManager::authenticateUser(const QString &personalNr, const QString &plainPassword)
{
    AuthResult result;

    if (personalNr.trimmed().isEmpty() || plainPassword.isEmpty()) {
        result.errorMessage = "Bitte Personalnummer und Passwort eingeben.";
        return result;
    }

    QSqlQuery query(m_db);
    query.prepare("SELECT Typ, Name, Passwort FROM mitarbeiter WHERE PersonalNr = :pnr");
    query.bindValue(":pnr", personalNr.trimmed());

    if (!query.exec()) {
        result.errorMessage = "Die Anmeldung konnte nicht geprüft werden. "
                              "Bitte Verbindung und Datenbank prüfen.";
        return result;
    }

    if (!query.next()) {
        result.errorMessage = "Ungültige Personalnummer oder falsches Passwort.";
        return result;
    }

    const QString storedHash = query.value("Passwort").toString();
    bool needsMigration = false;

    if (!SecurityHelper::verifyPassword(plainPassword, storedHash, &needsMigration)) {
        result.errorMessage = "Ungültige Personalnummer oder falsches Passwort.";
        return result;
    }

    // Automatische Migration alter MD5-Hashes auf gesalzenes SHA-256
    if (needsMigration) {
        QSqlQuery migrateQuery(m_db);
        migrateQuery.prepare("UPDATE mitarbeiter SET Passwort = :newHash WHERE PersonalNr = :pnr");
        migrateQuery.bindValue(":newHash", SecurityHelper::hashPassword(plainPassword));
        migrateQuery.bindValue(":pnr", personalNr.trimmed());
        if (!migrateQuery.exec()) {
            result.errorMessage = "Anmeldung erfolgreich, aber das alte Passwort-Format "
                                  "konnte nicht aktualisiert werden. Bitte Administrator kontaktieren.";
            return result;
        }
    }

    result.success = true;
    result.userTyp = query.value("Typ").toString();
    result.fullName = query.value("Name").toString();
    return result;
}

bool DatabaseManager::changePassword(const QString &personalNr, const QString &oldPlainPw, const QString &newPlainPw, QString &outError)
{
    if (newPlainPw.length() < 6) {
        outError = "Das neue Passwort muss mindestens 6 Zeichen lang sein.";
        return false;
    }

    AuthResult check = authenticateUser(personalNr, oldPlainPw);
    if (!check.success) {
        outError = "Das aktuelle Passwort ist nicht korrekt.";
        return false;
    }

    QSqlQuery upd(m_db);
    upd.prepare("UPDATE mitarbeiter SET Passwort = :neu WHERE PersonalNr = :pnr");
    upd.bindValue(":neu", SecurityHelper::hashPassword(newPlainPw));
    upd.bindValue(":pnr", personalNr);

    if (!upd.exec()) {
        outError = upd.lastError().text();
        return false;
    }
    return true;
}

bool DatabaseManager::callProcedure(const QString &sqlCall, const QVariantList &params, QString &outError)
{
    outError.clear();
    if (!m_db.transaction()) {
        outError = m_db.lastError().text();
        if (outError.isEmpty())
            outError = "Could not start a database transaction.";
        return false;
    }

    auto rollback = [&]() {
        if (!m_db.rollback()) {
            const QString rollbackError = m_db.lastError().text();
            outError += "\nRollback failed";
            if (!rollbackError.isEmpty())
                outError += ": " + rollbackError;
        }
    };

    QSqlQuery query(m_db);
    if (!query.prepare(sqlCall)) {
        outError = query.lastError().text();
        query.finish();
        rollback();
        return false;
    }

    for (int i = 0; i < params.size(); ++i) {
        query.bindValue(i, params.at(i));
    }

    if (!query.exec()) {
        outError = query.lastError().text();
        query.finish();
        rollback();
        return false;
    }

    query.finish();
    if (!m_db.commit()) {
        outError = m_db.lastError().text();
        if (outError.isEmpty())
            outError = "Could not commit the database transaction.";
        rollback();
        return false;
    }

    return true;
}

QStringList DatabaseManager::fetchTableNames() const
{
    QStringList tables;
    QSqlQuery q(m_db);
    if (q.exec("SHOW TABLES")) {
        while (q.next()) {
            const QString name = q.value(0).toString();
            if (!name.endsWith("_backup", Qt::CaseInsensitive)) {
                tables.append(name);
            }
        }
    }
    return tables;
}
