// Kaeru — Windows light/dark watcher (ADR-007).
// Qt's QStyleHints follows the Windows personalisation setting and emits
// colorSchemeChanged on WM_SETTINGCHANGE/ImmersiveColorSet.
#pragma once
#include "platform/ThemeWatcher.h"

namespace kaeru {

class WindowsThemeWatcher final : public ThemeWatcher {
    Q_OBJECT
public:
    explicit WindowsThemeWatcher(QObject* parent = nullptr);

    ColorScheme scheme() const override { return m_scheme; }
    bool available() const override { return m_available; }

private:
    void setFromQt(Qt::ColorScheme scheme);

    ColorScheme m_scheme = ColorScheme::Unknown;
    bool m_available = false;
};

} // namespace kaeru
