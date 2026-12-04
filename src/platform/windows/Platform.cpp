// Kaeru — Windows platform factory (power requests + WTS + registry + pipe).
#include "platform/Platform.h"

#include "platform/windows/WindowsAutostartBackend.h"
#include "platform/windows/WindowsInhibitBackend.h"
#include "platform/windows/WindowsLockMonitor.h"
#include "platform/windows/WindowsNotifications.h"
#include "platform/windows/WindowsPowerMonitor.h"
#include "platform/windows/WindowsSingleInstance.h"
#include "platform/windows/WindowsThemeWatcher.h"

namespace kaeru {

PlatformServices createPlatformServices(QObject* parent)
{
    PlatformServices services;
    services.inhibitionBackends.emplace_back(
        std::make_unique<WindowsInhibitBackend>(parent));
    services.powerMonitor = std::make_unique<WindowsPowerMonitor>(parent);
    services.lockMonitor = std::make_unique<WindowsLockMonitor>(parent);
    services.notifications = std::make_unique<WindowsNotifications>(parent);
    services.autostart = std::make_unique<WindowsAutostartBackend>(parent);
    services.themeWatcher = std::make_unique<WindowsThemeWatcher>(parent);
    return services;
}

std::unique_ptr<SingleInstance> createSingleInstance(QObject* parent)
{
    return std::make_unique<WindowsSingleInstance>(parent);
}

} // namespace kaeru
