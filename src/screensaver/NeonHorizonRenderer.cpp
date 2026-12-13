#include "NeonHorizonRenderer.h"
#include "NeonPlaceholders.h"

#include <QImageReader>
#include <QPainterPath>
#include <algorithm>
#include <cmath>

namespace kaeru {

using namespace neon;

namespace {

int jsRound(double v)
{
    return int(std::floor(v + 0.5));
}

struct Projection {
    int x = 0;
    int y = 0;
    int w = 0;
    double scale = 0.0;
};

Projection project(double worldX, double worldY, double worldZ, double camX, double camY,
                   double camZ, int lowW, int lowH)
{
    const double scale = kCameraDepth / std::max(1.0, worldZ - camZ);
    return { jsRound(lowW / 2.0 + scale * (worldX - camX) * lowW / 2.0),
             jsRound(lowH / 2.0 - scale * (worldY - camY) * lowH / 2.0),
             jsRound(scale * kRoadWidth * lowW / 2.0), scale };
}

void drawQuad(QPainter& p, const QColor& color, int x1, int y1, int w1, int x2, int y2, int w2)
{
    QPainterPath path;
    path.moveTo(x1 - w1, y1);
    path.lineTo(x2 - w2, y2);
    path.lineTo(x2 + w2, y2);
    path.lineTo(x1 + w1, y1);
    path.closeSubpath();
    p.fillPath(path, color);
}

QImage loadAssetImage(const QString& path, const QImage& fallback)
{
    if (path.isEmpty())
        return fallback;
    QImageReader reader(path);
    const QSize size = reader.size();
    if (!size.isValid() || size.width() > 2048 || size.height() > 2048 ||
        qint64(size.width()) * size.height() > 4'000'000)
        return fallback;
    QImage img = reader.read();
    return img.isNull() ? fallback : img;
}

} // namespace

NeonHorizonRenderer::NeonHorizonRenderer() : m_track(buildTrack()) {}

void NeonHorizonRenderer::loadAssets(const QString& assetDir)
{
    const auto fromDir = [&assetDir](const QString& name) {
        return assetDir.isEmpty() ? QString() : assetDir + QLatin1Char('/') + name;
    };
    m_car = loadAssetImage(fromDir(QStringLiteral("car.png")), makeCarPlaceholder());
    m_panorama = loadAssetImage(fromDir(QStringLiteral("panorama.png")), makePanoramaPlaceholder());
    m_palm = loadAssetImage(fromDir(QStringLiteral("palm.png")), makePalmPlaceholder());
    m_lighthouse =
        loadAssetImage(fromDir(QStringLiteral("lighthouse.png")), makeLighthousePlaceholder());
}

void NeonHorizonRenderer::start(const QVariantMap& config, qint64 startEpochMs,
                                const QString& assetDir)
{
    Q_UNUSED(config)
    Q_UNUSED(startEpochMs)
    loadAssets(assetDir);
    m_started = true;
}

void NeonHorizonRenderer::stop()
{
    m_started = false;
    m_car = QImage();
    m_panorama = QImage();
    m_palm = QImage();
    m_lighthouse = QImage();
    m_buffer = QImage();
    m_nightBuffer = QImage();
    m_beamMask = QImage();
    m_beamTint = QImage();
    m_beamStrip = QImage();
    m_skySize = QSize();
    m_skyStars.clear();
}

void NeonHorizonRenderer::drawSky(QPainter& p, int w, int h, double position, double playerX) const
{
    const int horizon = jsRound(h * 0.55);
    QLinearGradient grad(0, 0, 0, horizon);
    grad.setColorAt(0.0, QColor(0x3b, 0x1f, 0x5c));
    grad.setColorAt(0.6, QColor(0xd6, 0x33, 0x6c));
    grad.setColorAt(1.0, QColor(0xff, 0xc8, 0x57));
    p.fillRect(QRectF(0, 0, w, h), grad);

    if (m_panorama.isNull() || m_panorama.width() <= 0)
        return;
    const int ph = horizon + 20;
    const int pw = qMax(1, jsRound(ph * double(m_panorama.width()) / double(m_panorama.height())));
    const int period = pw * 2;
    const int y = horizon - ph + 18;
    double offset = (position / double(kTrackLength)) * period + playerX * w * 0.35;
    offset = std::fmod(offset, double(period));
    if (offset < 0)
        offset += period;
    for (double x = -offset - period; x < w + period; x += period) {
        p.drawImage(QRectF(x, y, pw, ph), m_panorama);
        p.save();
        p.translate(x + period, 0);
        p.scale(-1.0, 1.0);
        p.drawImage(QRectF(0, y, pw, ph), m_panorama);
        p.restore();
    }
}

void NeonHorizonRenderer::drawHeadlights(QPainter& scene, QPainter& nightPainter,
                                          const VehicleGeometry& vehicle,
                                          const QList<RoadSpan>& road, qint64 elapsedMs, int w,
                                          int h) const
{
    // Binary switching (see NeonMath.h): full beam or nothing, both lamps
    // together, identical elapsed time always yields the same state. Any
    // alpha variation along the beam is spatial falloff with distance
    // only -- never a temporal fade.
    if (!headlightsActive(elapsedMs) || road.isEmpty())
        return;

    const double srcY = vehicle.frontLamps[0].y();
    const int farY = qMax(2, int(road.last().yTop) + 1);
    if (farY >= int(srcY))
        return;
    // Vehicle silhouette (body + driver incl. ears above the head rect):
    // the beam pool is occluded by the vehicle itself, so light can never
    // fall on the driver or cockpit.
    const QRectF silhouette(vehicle.body.left(),
                            vehicle.driverHead.top() - vehicle.driverHead.height() * 0.35,
                            vehicle.body.width(),
                            vehicle.groundY - vehicle.driverHead.top() +
                                vehicle.driverHead.height() * 0.35);
    const QList<BeamInterval> intervals = headlightBeamIntervals(
        vehicle.frontLamps[0].x(), vehicle.frontLamps[1].x(), srcY, road, farY, silhouette);
    if (intervals.isEmpty())
        return;

    // Reused intermediates: resize only when the buffer size changes.
    if (m_beamMask.size() != QSize(w, h)) {
        m_beamMask = QImage(QSize(w, h), QImage::Format_ARGB32);
        m_beamTint = QImage(QSize(w, h), QImage::Format_ARGB32);
    }
    if (m_beamStrip.isNull()) {
        // Cached horizontal falloff profile (0 -> peak -> 0), stretched
        // per interval instead of constructing a gradient per row.
        m_beamStrip = QImage(256, 1, QImage::Format_ARGB32);
        for (int x = 0; x < 256; ++x) {
            const double u = double(x) / 255.0;
            double a = 0.0;
            if (u < 0.5)
                a = u * 2.0;
            else
                a = (1.0 - u) * 2.0;
            a = a * a * (3.0 - 2.0 * a);  // smoothstep
            m_beamStrip.setPixelColor(x, 0, QColor(255, 255, 255, qRound(255.0 * a)));
        }
    }
    QImage& mask = m_beamMask;
    mask.fill(Qt::transparent);
    {
        QPainter mp(&mask);
        mp.setRenderHint(QPainter::Antialiasing, false);
        mp.setRenderHint(QPainter::SmoothPixmapTransform, false);
        for (const BeamInterval& iv : intervals) {
            if (iv.x1 <= iv.x0)
                continue;
            mp.setOpacity(qBound(0.0, iv.strength, 1.0));
            mp.drawImage(QRectF(iv.x0, iv.y, iv.x1 - iv.x0, 1), m_beamStrip,
                         QRectF(0, 0, 256, 1));
        }
        mp.setOpacity(1.0);
    }

    // Warm tint under the night overlay (screen-blended, subtle).
    QImage& tint = m_beamTint;
    tint.fill(QColor(255, 196, 128, 255));
    {
        QPainter tp(&tint);
        tp.setCompositionMode(QPainter::CompositionMode_SourceIn);
        tp.drawImage(0, 0, mask);
    }
    scene.save();
    scene.setCompositionMode(QPainter::CompositionMode_Screen);
    scene.setOpacity(0.5);
    scene.drawImage(0, 0, tint);
    scene.restore();

    // Reveal the road inside the beam by erasing the night overlay there.
    nightPainter.save();
    nightPainter.setCompositionMode(QPainter::CompositionMode_DestinationOut);
    nightPainter.drawImage(0, 0, mask);
    nightPainter.restore();
}

void NeonHorizonRenderer::drawRearLights(QPainter& p, double night,
                                          const VehicleGeometry& vehicle) const
{
    if (night < 0.02)
        return;
    // Glow and core share the painted lamp centres from the shared
    // vehicle geometry, so they cannot drift from the lamp bodies at any
    // car size, sway or lean.
    const double glowRadius = qMax(3.0, vehicle.rearLampRadius * 1.15);
    const double lampSize = qMax(2.0, vehicle.rearLampRadius * 2.0 * 0.98);
    const double coreSize = qMax(1.0, vehicle.rearLampCoreSize);

    p.save();
    p.setCompositionMode(QPainter::CompositionMode_Screen);
    for (const QPointF& centre : vehicle.rearLamps) {
        QRadialGradient glow(centre, glowRadius);
        QColor c0(255, 30, 48);
        c0.setAlpha(qRound(255.0 * night * 0.34));
        QColor c1(230, 18, 38);
        c1.setAlpha(qRound(255.0 * night * 0.16));
        glow.setColorAt(0.0, c0);
        glow.setColorAt(0.45, c1);
        glow.setColorAt(1.0, QColor(180, 0, 20, 0));
        p.fillRect(QRectF(centre.x() - glowRadius, centre.y() - glowRadius,
                          glowRadius * 2.0, glowRadius * 2.0),
                   glow);
    }
    p.restore();

    p.save();
    p.setCompositionMode(QPainter::CompositionMode_Screen);
    p.setPen(Qt::NoPen);
    QColor lamp(0xe5, 0x1f, 0x35);
    lamp.setAlpha(qRound(255.0 * night * 0.78));
    const QColor core(0xff, 0x9a, 0x9d);
    for (const QPointF& centre : vehicle.rearLamps) {
        p.setBrush(lamp);
        p.drawEllipse(QRectF(centre.x() - lampSize / 2.0, centre.y() - lampSize / 2.0,
                             lampSize, lampSize));
        p.setBrush(core);
        p.drawEllipse(QRectF(centre.x() - coreSize / 2.0, centre.y() - coreSize / 2.0,
                             coreSize, coreSize));
    }
    p.restore();
}

void NeonHorizonRenderer::render(QPainter& painter, const QRectF& target, qint64 elapsedMs) const
{
    if (target.width() <= 0 || target.height() <= 0)
        return;
    const QSize bufSize = bufferSizeFor(target.size());
    const int W = bufSize.width();
    const int H = bufSize.height();
    if (m_buffer.size() != bufSize) {
        m_buffer = QImage(bufSize, QImage::Format_RGB32);
        m_nightBuffer = QImage(bufSize, QImage::Format_ARGB32);
    }

    const double position = positionAt(elapsedMs);
    const qint64 globalSeg = globalSegmentAt(elapsedMs);
    const int baseIndex = segmentIndexAt(position);
    const double percent = percentAt(position);
    const double playerX = m_started ? playerXAt(elapsedMs, m_track) : 0.0;

    QPainter p(&m_buffer);
    p.setRenderHint(QPainter::Antialiasing, false);
    p.setRenderHint(QPainter::SmoothPixmapTransform, false);

    drawSky(p, W, H, position, playerX);

    struct Drawn {
        int trackIndex;
        qint64 globalIndex;
        Projection proj;
        int clipY = 0;
    };
    QList<Drawn> drawn;
    drawn.reserve(kDrawDistance);
    QList<RoadSpan> roadSpans;
    roadSpans.reserve(kDrawDistance);

    const Segment& baseSeg = m_track[baseIndex];
    const Segment& nextSeg = m_track[(baseIndex + 1) % kTrackSegments];
    const double camY = kCameraHeight + baseSeg.y + (nextSeg.y - baseSeg.y) * percent;
    const double camX = playerX * kRoadWidth;

    double x = 0.0;
    double dx = -baseSeg.curve * percent;
    int maxY = H;
    for (int n = 0; n < kDrawDistance; ++n) {
        const int trackIndex = (baseIndex + n) % kTrackSegments;
        const Segment& seg = m_track[trackIndex];
        const double loopZ = (baseIndex + n >= kTrackSegments) ? double(kTrackLength) : 0.0;
        const double z1 = trackIndex * double(kSegmentLength) + loopZ;
        const double z2 = z1 + kSegmentLength;
        const Segment& next = m_track[(trackIndex + 1) % kTrackSegments];
        const Projection p1 = project(-x, seg.y, z1, camX, camY, position, W, H);
        const Projection p2 = project(-x - dx, next.y, z2, camX, camY, position, W, H);
        x += dx;
        dx += seg.curve;
        Drawn d{ trackIndex, globalSeg + n, p1, H };
        drawn.append(d);
        if (p1.scale <= 0 || p2.y >= maxY || p2.y >= p1.y)
            continue;
        const bool stripe = (((globalSeg + n) / 4) % 2) == 0;
        p.fillRect(QRectF(0, p2.y, W, p1.y - p2.y), stripe ? QColor(0x2e, 0xc4, 0xb6)
                                                           : QColor(0x26, 0xa6, 0x9a));
        drawQuad(p, stripe ? QColor(0xff, 0xc8, 0x57) : QColor(0xf4, 0xa2, 0x59),
                 p1.x, p1.y, int(p1.w * 1.25), p2.x, p2.y, int(p2.w * 1.25));
        drawQuad(p, stripe ? QColor(0xff, 0x6f, 0x61) : QColor(0xff, 0xf3, 0xe0),
                 p1.x, p1.y, int(p1.w * 1.1), p2.x, p2.y, int(p2.w * 1.1));
        drawQuad(p, stripe ? QColor(0x4a, 0x2c, 0x6b) : QColor(0x43, 0x26, 0x63),
                 p1.x, p1.y, p1.w, p2.x, p2.y, p2.w);
        if (stripe) {
            drawQuad(p, QColor(0xff, 0xf3, 0xe0), p1.x, p1.y, int(p1.w * 0.03),
                     p2.x, p2.y, int(p2.w * 0.03));
        }
        maxY = p2.y;
        drawn.last().clipY = maxY;
        roadSpans.append({ double(p2.y), double(p1.y), double(p2.x - p2.w), double(p2.x + p2.w),
                           double(p1.x - p1.w), double(p1.x + p1.w) });
    }

    // Roadside sprites, far to near. Height follows the reference formula
    // h = round(projectionScale * spriteScale * 2600 * H / 2), clipped to
    // the segment's clipY so nearer hills occlude correctly.
    for (int n = drawn.size() - 1; n > 0; --n) {
        const Drawn& d = drawn[n];
        struct SpriteRef {
            const QImage* img;
            double offset;
            double scaleFactor;
        };
        QList<SpriteRef> sprites;
        if (d.globalIndex % 12 == 0)
            sprites.append({ &m_palm, -1.6, 1.0 });
        if (d.globalIndex % 12 == 6)
            sprites.append({ &m_palm, 1.6, 1.0 });
        if (d.trackIndex == 60)
            sprites.append({ &m_lighthouse, 3.2, 2.2 });
        if (d.trackIndex == 700)
            sprites.append({ &m_lighthouse, -3.6, 2.2 });
        for (const SpriteRef& s : sprites) {
            if (s.img->isNull() || s.img->height() <= 0)
                continue;
            const double sx = d.proj.x + s.offset * d.proj.w;
            const int spriteH = jsRound(d.proj.scale * s.scaleFactor * 2600.0 * H / 2.0);
            if (spriteH < 2)
                continue;
            const int spriteW = jsRound(spriteH * double(s.img->width()) / double(s.img->height()));
            p.save();
            p.setClipRect(QRectF(0, 0, W, qMax(0, d.clipY)));
            p.drawImage(QRectF(jsRound(sx - spriteW / 2.0), d.proj.y - spriteH, spriteW, spriteH),
                        *s.img);
            p.restore();
        }
    }
    p.end();

    // Car + lighting passes draw onto the low-res buffer.
    QPainter lp(&m_buffer);
    lp.setRenderHint(QPainter::Antialiasing, false);
    lp.setRenderHint(QPainter::SmoothPixmapTransform, false);

    const int cw = jsRound(qMin(double(W), H * 1.6) * 0.32);
    const double carAspect = (!m_car.isNull() && m_car.height() > 0)
                                 ? double(m_car.width()) / double(m_car.height())
                                 : 1.58;
    const int ch = jsRound(cw / carAspect);
    const int bob = bobAt(elapsedMs);
    const int lean = jsRound(curveAt(m_track, position) * 2.0);
    const int carX = jsRound(W / 2.0) + lean;
    const int carY = H - ch - jsRound(H * 0.04) + bob;
    const VehicleGeometry vehicle = vehicleGeometryFor(carX, carY, cw, ch);
    if (!m_car.isNull()) {
        QColor shadow(20, 8, 40);
        shadow.setAlpha(qRound(255.0 * 0.45));
        // Ground shadow stays planted (bob cancels) under the body bounds.
        lp.fillRect(QRectF(vehicle.body.center().x() - vehicle.body.width() * 0.46,
                           vehicle.groundY - 2 - bob, vehicle.body.width() * 0.92,
                           qMax(2, jsRound(H * 0.02))),
                    shadow);
        lp.drawImage(QRectF(carX - cw / 2.0, carY, cw, ch), m_car);
    }

    const double night = nightAt(elapsedMs);
    const double dusk = duskAt(night);
    if (dusk > 0.0) {
        lp.save();
        lp.setCompositionMode(QPainter::CompositionMode_SoftLight);
        QColor tint(0xff, 0x87, 0x58);
        tint.setAlpha(qRound(255.0 * dusk * 0.18));
        lp.fillRect(m_buffer.rect(), tint);
        lp.restore();
    }

    if (night > 0.0) {
        m_nightBuffer.fill(Qt::transparent);
        QPainter np(&m_nightBuffer);
        np.setRenderHint(QPainter::Antialiasing, false);
        QColor nightColor(2, 3, 12);
        // Near-pitch-black at deep night; the headlight cut-outs are then
        // the only light on the road ahead.
        nightColor.setAlpha(qRound(255.0 * std::pow(night, 1.1) * 0.995));
        np.fillRect(m_nightBuffer.rect(), nightColor);
        drawHeadlights(lp, np, vehicle, roadSpans, elapsedMs, W, H);
        np.end();
        lp.drawImage(0, 0, m_nightBuffer);
    }

    // Headlamp anchor glows drawn after the night overlay (like the rear
    // lamps) so the beams visibly originate at the car's front lamps even
    // when the body is darkened at deep night.
    if (headlightsActive(elapsedMs)) {
        const double r = qMax(1.5, vehicle.rearLampRadius * 0.45);
        lp.save();
        lp.setCompositionMode(QPainter::CompositionMode_Screen);
        lp.setPen(Qt::NoPen);
        lp.setBrush(QColor(255, 218, 150, 200));
        for (const QPointF& centre : vehicle.frontLamps)
            lp.drawEllipse(QRectF(centre.x() - r, centre.y() - r, r * 2, r * 2));
        lp.restore();
    }

    // Sparse natural starfield + crescent moon (no constellation diagrams).
    // Both share the coherent celestial parallax offset derived from the
    // camera lateral state; twinkle/moon fade are pure functions of
    // elapsed time and the night factor.
    {
        const double mFade = moonFade(night);
        const double sFade = starFade(night);
        if (mFade > 0.01 || sFade > 0.01) {
            if (m_skySize != bufSize) {
                m_skySize = bufSize;
                m_skyStars = starfieldLayout(W, H);
            }
            const int skyOff = celestialOffsetPx(playerX, W);
            if (mFade > 0.01) {
                const MoonGeometry moon = moonGeometryFor(W, H);
                const QPointF mc(moon.center.x() + skyOff, moon.center.y());
                // Subtle glow.
                QRadialGradient glow(mc, moon.radius * 2.6);
                QColor glowColor(245, 234, 210);
                glowColor.setAlpha(qRound(255.0 * 0.15 * mFade));
                glow.setColorAt(0.0, glowColor);
                QColor glowEnd(245, 234, 210, 0);
                glow.setColorAt(1.0, glowEnd);
                lp.fillRect(
                    QRectF(mc.x() - moon.radius * 2.6, mc.y() - moon.radius * 2.6,
                           moon.radius * 5.2, moon.radius * 5.2),
                    glow);
                // Crescent: lit disc minus offset shadow disc.
                QPainterPath disc;
                disc.addEllipse(mc, moon.radius, moon.radius);
                QPainterPath shadowDisc;
                shadowDisc.addEllipse(QPointF(mc.x() + moon.radius * 0.52,
                                              mc.y() - moon.radius * 0.18),
                                      moon.radius * 0.92, moon.radius * 0.92);
                const QPainterPath crescent = disc.subtracted(shadowDisc);
                QColor moonColor(245, 234, 210);
                moonColor.setAlpha(qRound(255.0 * mFade));
                lp.fillPath(crescent, moonColor);
            }
            if (sFade > 0.01) {
                for (const SkyStar& star : m_skyStars) {
                    const double alpha =
                        star.baseAlpha * starBrightness(star.id, elapsedMs) * sFade;
                    QColor c = star.color;
                    c.setAlpha(qBound(0, qRound(255.0 * alpha), 255));
                    const int sx2 = qBound(0, qRound(star.pos.x()) + skyOff, W - 1);
                    const int sy2 = qRound(star.pos.y());
                    lp.fillRect(QRectF(sx2 - star.radius / 2.0, sy2 - star.radius / 2.0,
                                       star.radius, star.radius),
                                c);
                }
            }
        }
    }

    drawRearLights(lp, night, vehicle);
    lp.end();

    painter.save();
    painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
    painter.drawImage(target, m_buffer);
    painter.restore();
}

} // namespace kaeru
