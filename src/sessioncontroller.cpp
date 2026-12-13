#include "sessioncontroller.h"

SessionController::SessionController(QObject *parent)
    : QObject(parent)
{
}

bool SessionController::beginSession(const QString &personalNumber, const QString &userType,
                                     const QString &fullName)
{
    const Role role = roleFromUserType(userType);
    if (role == Role::None || personalNumber.trimmed().isEmpty())
        return false;

    m_role = role;
    m_personalNumber = personalNumber.trimmed();
    m_userType = userType.trimmed();
    m_fullName = fullName.trimmed();
    emit sessionStarted();
    return true;
}

void SessionController::endSession()
{
    if (!isActive())
        return;

    m_role = Role::None;
    m_personalNumber.clear();
    m_userType.clear();
    m_fullName.clear();
    emit sessionEnded();
}

bool SessionController::isActive() const
{
    return m_role != Role::None && !m_personalNumber.isEmpty();
}

SessionController::Role SessionController::role() const
{
    return m_role;
}

QString SessionController::roleName() const
{
    return m_userType;
}

QString SessionController::personalNumber() const
{
    return m_personalNumber;
}

QString SessionController::fullName() const
{
    return m_fullName;
}

QString SessionController::displayName() const
{
    return m_fullName.isEmpty() ? m_personalNumber : m_fullName;
}

bool SessionController::canOpenDashboard() const
{
    return m_role == Role::Admin || m_role == Role::Purchasing;
}

SessionController::Role SessionController::roleFromUserType(const QString &userType)
{
    const QString normalized = userType.trimmed().toLower();
    if (normalized == "admin")
        return Role::Admin;
    if (normalized == "lagermitarbeiter")
        return Role::Warehouse;
    if (normalized == "kaufleute")
        return Role::Purchasing;
    return Role::None;
}
