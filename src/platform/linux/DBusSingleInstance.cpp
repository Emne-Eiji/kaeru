#include "DBusSingleInstance.h"
#include "app/ControlService.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QJsonDocument>
#include <QJsonObject>

namespace kaeru {

namespace {
const char* kControlPath = "/io/github/kaeru/Kaeru";
const char* kControlInterface = "io.github.kaeru.Kaeru.Control1";
} // namespace

DBusSingleInstance::DBusSingleInstance(QObject* parent)
    : SingleInstance(parent)
{
}

bool DBusSingleInstance::tryAcquire()
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    // No AllowReplacement: a second launch must forward to the running
    // instance and exit, never take over (spec §7 single instance). D-Bus
    // releases names of dead connections automatically, so replacement is
    // unnecessary even after a crash.
    const QDBusReply<QDBusConnectionInterface::RegisterServiceReply> reply =
        bus.interface()->registerService(
            QStringLiteral(KAERU_APP_ID),
            QDBusConnectionInterface::DontQueueService);
    // A name clash is NOT a D-Bus error: it comes back as a valid reply with
    // ServiceNotRegistered — check the value, not just validity.
    m_primary = reply.isValid()
        && reply.value() == QDBusConnectionInterface::ServiceRegistered;
    return m_primary;
}

bool DBusSingleInstance::activateExisting()
{
    QDBusInterface control(QStringLiteral(KAERU_APP_ID),
        QString::fromLatin1(kControlPath), QString::fromLatin1(kControlInterface),
        QDBusConnection::sessionBus());
    if (!control.isValid())
        return false;
    control.asyncCall(QStringLiteral("ShowWindow"));
    return true;
}

QString DBusSingleInstance::runningVersion()
{
    QDBusInterface control(QStringLiteral(KAERU_APP_ID),
        QString::fromLatin1(kControlPath), QString::fromLatin1(kControlInterface),
        QDBusConnection::sessionBus());
    if (!control.isValid())
        return QString();

    // New builds report Version directly.
    const QDBusReply<QString> version = control.call(QStringLiteral("Version"));
    if (version.isValid() && !version.value().trimmed().isEmpty())
        return version.value().trimmed();

    // Older builds (0.2.0) have no Version method but Status returns JSON.
    const QDBusReply<QString> status = control.call(QStringLiteral("Status"));
    if (status.isValid()) {
        const QJsonDocument document =
            QJsonDocument::fromJson(status.value().toUtf8());
        if (document.isObject())
            return document.object().value(QStringLiteral("version")).toString();
    }
    return QString();
}

bool DBusSingleInstance::requestQuit()
{
    QDBusInterface control(QStringLiteral(KAERU_APP_ID),
        QString::fromLatin1(kControlPath), QString::fromLatin1(kControlInterface),
        QDBusConnection::sessionBus());
    if (!control.isValid())
        return false;
    control.call(QDBus::NoBlock, QStringLiteral("Quit"));
    return true;
}

} // namespace kaeru
