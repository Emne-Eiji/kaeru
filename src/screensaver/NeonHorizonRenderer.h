// Kaeru — Neon Horizon renderer (autonomous pixel-road attract mode).
// Clean-room reimplementation in native Qt6 from the approved specification:
// 1,220-segment closed loop, 240 s cosine atmosphere, deterministic camera.
// Artwork is loaded from the asset directory when supplied, otherwise
// original in-code placeholders are used (see NeonPlaceholders).
#pragma once
#include "NeonMath.h"
#include "ScreensaverRenderer.h"

#include <QImage>

namespace kaeru {

class NeonHorizonRenderer final : public ScreensaverRenderer {
public:
    NeonHorizonRenderer();

    QString id() const override { return QStringLiteral("neon-horizon"); }
    QString displayName() const override { return QStringLiteral("Neon Horizon"); }
    QString description() const override
    {
        return QStringLiteral("A dark open-top GT prototype cruises an endless coastal "
                              "road, headlights burning through the night. "
                              "Day fades to night and back over four minutes.");
    }

    void start(const QVariantMap& config, qint64 startEpochMs,
               const QString& assetDir = QString()) override;
    void stop() override;
    void render(QPainter& painter, const QRectF& target, qint64 elapsedMs) const override;
    bool animated() const override { return true; }

    // Exposed for tests/validation.
    const QList<neon::Segment>& track() const { return m_track; }
    static QSize bufferSizeFor(const QSizeF& target) { return neon::bufferSizeFor(target); }

private:
    void loadAssets(const QString& assetDir);
    void drawSky(QPainter& p, int w, int h, double position, double playerX) const;
    void drawHeadlights(QPainter& scene, QPainter& nightPainter,
                        const neon::VehicleGeometry& vehicle,
                        const QList<neon::RoadSpan>& road, qint64 elapsedMs, int w, int h) const;
    void drawRearLights(QPainter& p, double night, const neon::VehicleGeometry& vehicle) const;

    QList<neon::Segment> m_track;
    bool m_started = false;

    QImage m_car;
    QImage m_panorama;
    QImage m_palm;
    QImage m_lighthouse;

    mutable QImage m_buffer;
    mutable QImage m_nightBuffer;
    // Reused per-frame beam intermediates (resized only on buffer change;
    // no per-frame allocations in the lighting path).
    mutable QImage m_beamMask;
    mutable QImage m_beamTint;
    mutable QImage m_beamStrip;
    // Cached starfield layout for the current buffer size.
    mutable QSize m_skySize;
    mutable QList<neon::SkyStar> m_skyStars;
};

} // namespace kaeru
