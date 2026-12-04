#include "WindowsNotifications.h"

#include <windows.h>

namespace kaeru {

WindowsNotifications::WindowsNotifications(QObject* parent)
    : Notifications(parent)
{
}

bool WindowsNotifications::available() const
{
    // GetShellWindow() is null when Explorer's shell is not running; a tray
    // balloon would otherwise be silently dropped.
    return GetShellWindow() != nullptr;
}

void WindowsNotifications::notify(const QString& title, const QString& body,
                                  const QString& iconName, const QString& soundName)
{
    Q_UNUSED(iconName) // the tray icon is the notification identity
    emit notifyRequested(title, body, soundName);
}

} // namespace kaeru
