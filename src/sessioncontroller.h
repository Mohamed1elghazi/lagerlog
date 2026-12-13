#pragma once

#include <QObject>
#include <QString>

class SessionController : public QObject
{
    Q_OBJECT

public:
    enum class Role {
        None,
        Admin,
        Warehouse,
        Purchasing
    };
    Q_ENUM(Role)

    explicit SessionController(QObject *parent = nullptr);

    bool beginSession(const QString &personalNumber, const QString &userType,
                      const QString &fullName);
    void endSession();

    bool isActive() const;
    Role role() const;
    QString roleName() const;
    QString personalNumber() const;
    QString fullName() const;
    QString displayName() const;
    bool canOpenDashboard() const;

signals:
    void sessionStarted();
    void sessionEnded();

private:
    static Role roleFromUserType(const QString &userType);

    Role m_role = Role::None;
    QString m_personalNumber;
    QString m_userType;
    QString m_fullName;
};
