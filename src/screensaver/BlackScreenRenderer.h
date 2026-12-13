// Kaeru — Black Screen renderer: pure #000000, no settings, no timer.
#pragma once
#include "ScreensaverRenderer.h"

namespace kaeru {

class BlackScreenRenderer final : public ScreensaverRenderer {
public:
    QString id() const override { return QStringLiteral("black-screen"); }
    QString displayName() const override { return QStringLiteral("Black Screen"); }
    QString description() const override
    {
        return QStringLiteral("Displays a pure black screen.");
    }

    void render(QPainter& painter, const QRectF& target, qint64 elapsedMs) const override
    {
        Q_UNUSED(elapsedMs)
        painter.fillRect(target, QColor(0x00, 0x00, 0x00));
    }

    bool animated() const override { return false; }
};

} // namespace kaeru
