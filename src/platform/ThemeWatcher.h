// Kaeru — light/dark theme observation interface (ADR-007)
// Linux follows the XDG desktop portal; Windows follows Qt's platform
// colour scheme (QStyleHints), which tracks the Windows personalisation
// setting. Unknown means "no answer yet"; callers fall back safely.
#pragma once
#include "platform/ColorScheme.h"

#include <QObject>

namespace kaeru {

class ThemeWatcher : public QObject {
    Q_OBJECT
public:
    explicit ThemeWatcher(QObject* parent = nullptr)
        : QObject(parent)
    {
    }
    ~ThemeWatcher() override = default;

    virtual ColorScheme scheme() const = 0;
    virtual bool available() const = 0;

signals:
    void schemeChanged(ColorScheme scheme);
};

} // namespace kaeru
