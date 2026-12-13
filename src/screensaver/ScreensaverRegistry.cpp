#include "ScreensaverRegistry.h"
#include "BlackScreenRenderer.h"
#include "ColorShiftRenderer.h"
#include "NeonHorizonRenderer.h"

namespace kaeru {

QList<ScreensaverInfo> ScreensaverRegistry::builtinInfos()
{
    QList<ScreensaverInfo> infos;
    auto add = [&infos](ScreensaverRenderer& probe) {
        infos.append({ probe.id(), probe.displayName(), probe.description(), true, QString() });
    };
    NeonHorizonRenderer neon;
    add(neon);
    ColorShiftRenderer color;
    add(color);
    BlackScreenRenderer black;
    add(black);
    return infos;
}

QStringList ScreensaverRegistry::allowedIds()
{
    return { QStringLiteral("neon-horizon"), QStringLiteral("color-shift"),
             QStringLiteral("black-screen") };
}

bool ScreensaverRegistry::isAllowedId(const QString& id)
{
    return allowedIds().contains(id);
}

bool ScreensaverRegistry::isBuiltinId(const QString& id)
{
    return isAllowedId(id);
}

std::unique_ptr<ScreensaverRenderer> ScreensaverRegistry::create(const QString& id)
{
    if (id == QLatin1String("neon-horizon"))
        return std::make_unique<NeonHorizonRenderer>();
    if (id == QLatin1String("color-shift"))
        return std::make_unique<ColorShiftRenderer>();
    if (id == QLatin1String("black-screen"))
        return std::make_unique<BlackScreenRenderer>();
    return nullptr;
}

} // namespace kaeru
