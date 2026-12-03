// Kaeru — platform factory (spec §5, ADR-00x platform split)
// Shared code calls these factories and sees only interfaces. The concrete
// adapters are selected at configure time by CMake, never by #ifdef here.
#pragma once
#include "core/InhibitionBackend.h"
#include "platform/AutostartBackend.h"
#include "platform/LockMonitor.h"
#include "platform/Notifications.h"
#include "platform/PowerMonitor.h"
#include "platform/ThemeWatcher.h"

#include <memory>
#include <vector>

namespace kaeru {

class SingleInstance;

struct PlatformServices {
    // Ordered by preference: lower index = preferred backend.
    std::vector<std::unique_ptr<InhibitionBackend>> inhibitionBackends;
    std::unique_ptr<PowerMonitor> powerMonitor;
    std::unique_ptr<LockMonitor> lockMonitor;
    std::unique_ptr<Notifications> notifications;
    std::unique_ptr<AutostartBackend> autostart;
    std::unique_ptr<ThemeWatcher> themeWatcher;
};

PlatformServices createPlatformServices(QObject* parent = nullptr);
std::unique_ptr<SingleInstance> createSingleInstance(QObject* parent = nullptr);

} // namespace kaeru
