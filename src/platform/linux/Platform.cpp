// Kaeru — Linux platform factory (portal + logind + XDG + D-Bus).
#include "platform/Platform.h"

#include "platform/linux/DBusSingleInstance.h"
#include "platform/linux/FreeDesktopNotifications.h"
#include "platform/linux/LogindInhibitBackend.h"
#include "platform/linux/LogindLockMonitor.h"
#include "platform/linux/LogindPowerMonitor.h"
#include "platform/linux/PortalInhibitBackend.h"
#include "platform/linux/PortalThemeWatcher.h"
#include "platform/linux/XdgAutostartBackend.h"

namespace kaeru {

PlatformServices createPlatformServices(QObject* parent)
{
    PlatformServices services;
    // Portal preferred (session-integrated); logind fallback for system sleep.
    services.inhibitionBackends.emplace_back(std::make_unique<PortalInhibitBackend>(parent));
    services.inhibitionBackends.emplace_back(std::make_unique<LogindInhibitBackend>(parent));
    services.powerMonitor = std::make_unique<LogindPowerMonitor>(parent);
    services.lockMonitor = std::make_unique<LogindLockMonitor>(parent);
    services.notifications = std::make_unique<FreeDesktopNotifications>(parent);
    services.autostart = std::make_unique<XdgAutostartBackend>(parent);
    services.themeWatcher = std::make_unique<PortalThemeWatcher>(parent);
    return services;
}

std::unique_ptr<SingleInstance> createSingleInstance(QObject* parent)
{
    return std::make_unique<DBusSingleInstance>(parent);
}

} // namespace kaeru
