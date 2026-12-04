// Kaeru — theme watcher: light/dark following the desktop (ADR-007)
// Uses the xdg-desktop-portal Settings interface (org.freedesktop.appearance
// color-scheme), a native API; falls back to system default when unavailable.
#pragma once
#include "platform/ThemeWatcher.h"

#include <QDBusVariant>
#include <QString>

namespace kaeru {

class PortalThemeWatcher final : public ThemeWatcher {
    Q_OBJECT
public:
    explicit PortalThemeWatcher(QObject* parent = nullptr);

    ColorScheme scheme() const override { return m_scheme; }
    bool available() const override { return m_available; }

private slots:
    void onSettingChanged(const QString& namespaceName, const QString& key, const QDBusVariant& value);
    void readInitial();

private:
    void setScheme(quint32 value);
    ColorScheme m_scheme = ColorScheme::Unknown;
    bool m_available = false;
};

} // namespace kaeru
