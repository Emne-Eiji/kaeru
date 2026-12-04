// Kaeru — Windows notifications. The tray controller owns the actual
// QSystemTrayIcon, so this adapter emits a request that TrayController turns
// into a native tray notification (Shell_NotifyIcon via Qt).
#pragma once
#include "platform/Notifications.h"

#include <QString>

namespace kaeru {

class WindowsNotifications final : public Notifications {
    Q_OBJECT
public:
    explicit WindowsNotifications(QObject* parent = nullptr);

    // A tray notification needs a notification area. If Explorer's shell is
    // not running there is nowhere honest to send it.
    bool available() const override;
    QString sourceName() const override
    {
        return QStringLiteral("Windows notification area");
    }
    void notify(const QString& title, const QString& body,
                const QString& iconName = QString(),
                const QString& soundName = QString()) override;
};

} // namespace kaeru
