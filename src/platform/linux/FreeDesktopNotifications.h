// Kaeru — desktop notifications via org.freedesktop.Notifications (spec §6.3)
// Nonintrusive: standard notifications; no fullscreen interruption; never
// changes system Do Not Disturb. Quiet hours are enforced by callers.
#pragma once
#include "platform/Notifications.h"

#include <QString>

namespace kaeru {

class FreeDesktopNotifications final : public Notifications {
    Q_OBJECT
public:
    explicit FreeDesktopNotifications(QObject* parent = nullptr);

    bool available() const override;
    QString sourceName() const override { return QStringLiteral("org.freedesktop.Notifications"); }
    // soundName: optional XDG sound name passed via the "sound-name" hint
    // (freedesktop notifications spec). Playback is delegated to the
    // notification daemon (GNOME 42 plays it via libcanberra); empty = none.
    void notify(const QString& title, const QString& body,
                const QString& iconName = QString(),
                const QString& soundName = QString()) override;

signals:
    void notificationClosed(uint id, uint reason);
    void notificationActioned(uint id, const QString& actionKey);

private:
    bool m_available = false;
};

} // namespace kaeru
