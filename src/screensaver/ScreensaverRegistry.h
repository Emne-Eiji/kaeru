// Kaeru — compile-time screensaver registry (the renderer allow-list).
// Imported packages may only reference renderer IDs returned here; the
// executable renderer is always one of these built-in implementations.
#pragma once
#include "ScreensaverRenderer.h"

#include <memory>

namespace kaeru {

struct ScreensaverInfo {
    QString id;
    QString displayName;
    QString description;
    bool builtin = true;
    QString assetDir;  // imported packages only; empty for built-ins
};

class ScreensaverRegistry final {
public:
    static QList<ScreensaverInfo> builtinInfos();
    static QStringList allowedIds();
    static bool isAllowedId(const QString& id);
    static bool isBuiltinId(const QString& id);
    // Creates a renderer instance for an allow-listed id, or nullptr.
    static std::unique_ptr<ScreensaverRenderer> create(const QString& id);
};

} // namespace kaeru
