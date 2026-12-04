#include "WindowsThemeWatcher.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QStyleHints>

namespace kaeru {

WindowsThemeWatcher::WindowsThemeWatcher(QObject* parent)
    : ThemeWatcher(parent)
{
    auto* gui = qobject_cast<QGuiApplication*>(QCoreApplication::instance());
    if (!gui || !gui->styleHints())
        return;

    m_available = true;
    setFromQt(gui->styleHints()->colorScheme());
    connect(gui->styleHints(), &QStyleHints::colorSchemeChanged, this,
            &WindowsThemeWatcher::setFromQt);
}

void WindowsThemeWatcher::setFromQt(Qt::ColorScheme scheme)
{
    const ColorScheme next = scheme == Qt::ColorScheme::Dark    ? ColorScheme::Dark
                           : scheme == Qt::ColorScheme::Light   ? ColorScheme::Light
                                                                : ColorScheme::Unknown;
    if (next == m_scheme)
        return;
    m_scheme = next;
    emit schemeChanged(m_scheme);
}

} // namespace kaeru
