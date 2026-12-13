#ifndef SECURITYHELPER_H
#define SECURITYHELPER_H

#include <QCryptographicHash>
#include <QString>
#include <QStringList>
#include <QUuid>

class SecurityHelper
{
public:
    // Erzeugt einen sicheren SHA-256-Hash mit zufälligem 16-Zeichen-Salt: "salt$hash"
    static QString hashPassword(const QString &plainPassword, QString salt = QString())
    {
        if (salt.isEmpty()) {
            salt = QUuid::createUuid().toString(QUuid::WithoutBraces).left(16);
        }
        const QByteArray saltedBytes = (salt + ":" + plainPassword).toUtf8();
        const QString hexHash = QString::fromLatin1(
            QCryptographicHash::hash(saltedBytes, QCryptographicHash::Sha256).toHex()
        );
        return salt + "$" + hexHash;
    }

    // Prüft ein Klartext-Passwort gegen den gespeicherten Datenbankwert
    // Unterstützt sowohl neues "salt$sha256" als auch Legacy-MD5 (für sanfte Migration)
    static bool verifyPassword(const QString &plainPassword, const QString &storedHash, bool *needsMigration = nullptr)
    {
        if (needsMigration) {
            *needsMigration = false;
        }

        // Fall 1: Modernes Format "salt$sha256"
        if (storedHash.contains('$')) {
            const QStringList parts = storedHash.split('$');
            if (parts.size() != 2) {
                return false;
            }
            return hashPassword(plainPassword, parts.at(0)) == storedHash;
        }

        // Fall 2: Legacy MD5 (32 Zeichen) -> prüfen und Migration markieren
        if (storedHash.length() == 32) {
            const QString md5 = QString::fromLatin1(
                QCryptographicHash::hash(plainPassword.toUtf8(), QCryptographicHash::Md5).toHex()
            );
            if (md5.compare(storedHash, Qt::CaseInsensitive) == 0) {
                if (needsMigration) {
                    *needsMigration = true;
                }
                return true;
            }
        }

        return false;
    }
};

#endif // SECURITYHELPER_H
