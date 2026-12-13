// Kaeru â€” Neon Horizon pure mathematics (no widgets, no clocks).
// All animation state is derived from elapsed milliseconds supplied by the
// host. Behavioural constants follow the approved Neon Horizon
// specification (clean-room reimplementation; see docs/decisions/ADR-010
// era screensaver specification and the Neon Horizon reconciliation).
#pragma once
#include <QColor>
#include <QList>
#include <QMap>
#include <QPointF>
#include <QPolygonF>
#include <QRectF>
#include <QSize>
#include <QtMath>

#include <cmath>

namespace kaeru::neon {

inline constexpr int kSegmentLength = 200;
inline constexpr int kRoadWidth = 2000;
inline constexpr int kDrawDistance = 160;
inline constexpr double kCameraDepth = 0.84;
inline constexpr double kCameraHeight = 1000.0;
inline constexpr int kSpeed = 5200;  // world units per second
inline constexpr int kTrackSegments = 1220;
inline constexpr int kTrackLength = kTrackSegments * kSegmentLength;  // 244000
inline constexpr qint64 kDayNightCycleMs = 240000;
// Lap duration is exactly 610000/13 ms (244000 units at 5200 u/s). 13 laps
// are exactly 610000 ms, which makes elapsed-time reduction integer-safe.
inline constexpr qint64 kLapCycleMs = 610000;
inline constexpr int kBufferShortSide = 180;

struct Segment {
    double curve = 0.0;
    double y = 0.0;
};

// Builds the closed-loop track. Hills complete exactly at section ends
// (ease sampled at (i+1)/count for elevation), so the final segment height
// is exactly zero and the loop closes without drift. Curve profiles keep
// the reference sin(pi*t) section shape sampled at i/count.
inline QList<Segment> buildTrack()
{
    struct Section {
        int count;
        double curve;
        double hill;
    };
    static const Section kSections[] = {
        { 120, 0.0, 0.0 }, { 150, 3.0, 1500.0 }, { 100, 0.0, -1500.0 },
        { 180, -4.0, 2500.0 }, { 120, 0.0, -2500.0 }, { 150, 2.5, 0.0 },
        { 140, -3.0, 1200.0 }, { 120, 2.0, -1200.0 }, { 140, 0.0, 0.0 },
    };
    QList<Segment> segments;
    segments.reserve(kTrackSegments);
    double y = 0.0;
    for (const Section& section : kSections) {
        const double startY = y;
        for (int i = 0; i < section.count; ++i) {
            const double tCurve = double(i) / double(section.count);
            const double tHill = double(i + 1) / double(section.count);
            const double ease = (1.0 - std::cos(tHill * M_PI)) / 2.0;
            y = startY + section.hill * ease;
            segments.append({ section.curve * std::sin(tCurve * M_PI), y });
        }
    }
    return segments;
}

// Road position in [0, TRACK_LENGTH), analytically from elapsed time.
// Elapsed is reduced modulo 13 laps (610000 ms exactly) first, so the
// multiplication can never drift or overflow for any realistic uptime.
inline double positionAt(qint64 elapsedMs)
{
    if (elapsedMs <= 0)
        return 0.0;
    const qint64 phaseMs = elapsedMs % kLapCycleMs;
    const qint64 distMilli = (phaseMs * kSpeed) % (qint64(kTrackLength) * 1000);
    return double(distMilli) / 1000.0;
}

// Global (unwrapped) segment index for elapsed time. Used only for stripe
// and palm phasing so patterns continue seamlessly across lap boundaries.
inline qint64 globalSegmentAt(qint64 elapsedMs)
{
    if (elapsedMs <= 0)
        return 0;
    return (elapsedMs * kSpeed) / (1000LL * kSegmentLength);  // = ms*26/1000
}

inline int segmentIndexAt(double position)
{
    int index = int(position / kSegmentLength) % kTrackSegments;
    return index < 0 ? index + kTrackSegments : index;
}

inline double percentAt(double position)
{
    const double p = position - int(position / kSegmentLength) * kSegmentLength;
    return p / kSegmentLength;
}

// Atmospheric night level in [0,1]: exactly 240 s cosine cycle.
inline double nightAt(qint64 elapsedMs)
{
    const double phase = double(elapsedMs % kDayNightCycleMs) / double(kDayNightCycleMs);
    return 0.5 - 0.5 * std::cos(phase * 2.0 * M_PI);
}

inline double duskAt(double night)
{
    const double a = night - 0.16;
    const double b = night - 0.84;
    return qMax(0.0, qMax(1.0 - std::abs(a) / 0.16, 1.0 - std::abs(b) / 0.16));
}

// Interpolated road curve at a position (for car lean).
inline double curveAt(const QList<Segment>& track, double position)
{
    const int base = segmentIndexAt(position);
    const int next = (base + 1) % kTrackSegments;
    const double percent = percentAt(position);
    return track[base].curve + (track[next].curve - track[base].curve) * percent;
}

// Deterministic camera lateral offset (road-width units), pure function of
// elapsed time â€” see the specification addendum Â§1 for the derivation.
//   target(t) = -0.08*curveAt(position(t)) + 0.15*sin(0.25*t),  t in seconds
//   dx/dt = 1.5*(target - x),  x(0) = 0
// The sway term is evaluated in closed form; the curve term is evaluated by
// exact exponential stepping over a trailing 12 s window (error < 1e-8),
// so cost is bounded and independent of rendering history.
inline double playerXAt(qint64 elapsedMs, const QList<Segment>& track)
{
    constexpr double k = 1.5;
    constexpr double w = 0.25;
    constexpr double amplitude = 0.15;
    const double t = double(elapsedMs) / 1000.0;

    const double denom = k * k + w * w;
    const double xSway = amplitude / denom *
        (k * k * std::sin(w * t) - k * w * std::cos(w * t) + k * w * std::exp(-k * t));

    constexpr double ds = double(kSegmentLength) / double(kSpeed);  // 1/26 s
    const double windowStart = qMax(0.0, t - 12.0);
    const qint64 g0 = qint64(std::floor(windowStart / ds));
    const qint64 g1 = qint64(std::floor(t / ds));
    double x = 0.0;
    if (g0 > 0)
        x = -0.08 * track[int(g0 % kTrackSegments)].curve;
    const double stepFactor = std::exp(-k * ds);
    for (qint64 g = g0; g < g1; ++g) {
        const double u = -0.08 * track[int(g % kTrackSegments)].curve;
        x = u + (x - u) * stepFactor;
    }
    const double rem = t - double(g1) * ds;
    if (rem > 0.0) {
        const double u = -0.08 * track[int(g1 % kTrackSegments)].curve;
        x = u + (x - u) * std::exp(-k * rem);
    }
    return xSway + x;
}

// 1 px engine-vibration bob, pure function of elapsed time.
inline int bobAt(qint64 elapsedMs)
{
    if (elapsedMs <= 0)
        return 0;
    return int((elapsedMs * 12 / 1000) % 2);
}

// --- Sparse natural starfield + crescent moon ---
// Deterministic hash-placed stars: no patterns, no lines, generous empty
// space. Mostly white/pale-blue with rare warm/cyan/violet accents and a
// restrained size/brightness hierarchy. Twinkle is a pure function of
// elapsed time; celestial parallax derives from the camera's lateral
// state (playerX) exactly like the distant scenery, far more subtly.
// The crescent moon shares the same celestial offset and fades in/out
// with the atmospheric night factor of the 240 s cycle.

struct SkyStar {
    int id = 0;         // deterministic index (placement/twinkle seed)
    QPointF pos;        // low-res pixel position (before celestial offset)
    int radius = 1;     // 1 or 2 px
    double baseAlpha = 1.0;
    QColor color = QColor(0xf4, 0xf6, 0xff);
};

struct MoonGeometry {
    QPointF center;
    double radius = 0.0;
};

inline MoonGeometry moonGeometryFor(int width, int height)
{
    MoonGeometry m;
    m.radius = qMax(6.0, qMin(width, height) * 0.055);
    m.center = { width * 0.78, height * 0.17 };
    return m;
}

inline quint32 skyHash(quint32 x)
{
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

// Sparse deterministic starfield for a W x H low-res buffer. Pure function
// of (W,H): identical arrangement on every call and every frame.
inline QList<SkyStar> starfieldLayout(int width, int height)
{
    QList<SkyStar> out;
    const MoonGeometry moon = moonGeometryFor(width, height);
    const int kCount = 72;
    for (int i = 0; i < kCount; ++i) {
        const quint32 h1 = skyHash(quint32(i) * 2654435761U + 12345U);
        const quint32 h2 = skyHash(h1 ^ 0x9e3779b9U);
        const quint32 h3 = skyHash(h2 ^ 0x85ebca6bU);
        QPointF pos{ double(h1 % 10000) / 10000.0 * width,
                     3.0 + double(h2 % 10000) / 10000.0 * height * 0.47 };
        // Keep generous clear space around the moon.
        const double dx = pos.x() - moon.center.x();
        const double dy = pos.y() - moon.center.y();
        if (std::sqrt(dx * dx + dy * dy) < moon.radius * 2.4)
            continue;
        SkyStar star;
        star.id = i;
        star.pos = pos;
        const int palette = int(h3 % 100);
        if (palette < 70)
            star.color = QColor(0xf4, 0xf6, 0xff);       // white
        else if (palette < 88)
            star.color = QColor(0xbc, 0xd3, 0xff);       // pale blue
        else if (palette < 94)
            star.color = QColor(0xff, 0xe3, 0xb3);       // warm yellow
        else if (palette < 98)
            star.color = QColor(0xb3, 0xf0, 0xe8);       // subtle cyan
        else
            star.color = QColor(0xd3, 0xbd, 0xf5);       // faint violet
        const int tier = int(h2 % 100);
        if (tier < 5) {
            star.radius = 2;
            star.baseAlpha = 0.95;
        } else if (tier < 20) {
            star.radius = 1;
            star.baseAlpha = 0.75;
        } else {
            star.radius = 1;
            star.baseAlpha = 0.38 + double(h3 % 100) / 100.0 * 0.30;
        }
        out.append(star);
    }
    return out;
}

// Gentle per-star twinkle in [0.75, 1.00] (anchors vary slightly more).
// Pure function of (id, elapsedMs): identical timestamps give identical
// brightness on every run and frame cadence.
inline double starBrightness(int id, qint64 elapsedMs)
{
    const double periodSec = 2.5 + double(skyHash(quint32(id) * 7919U + 17U) % 100) / 100.0 * 3.5;
    const double phase = double(skyHash(quint32(id) * 104729U + 3U) % 628) / 100.0;
    const double amp = (id % 17 == 0) ? 0.25 : 0.16;
    const double t = double(elapsedMs % 240000) / 1000.0;
    return 1.0 - amp * (0.5 - 0.5 * std::sin(2.0 * M_PI * t / periodSec + phase));
}

// Coherent celestial parallax: whole-sky horizontal offset derived from
// the camera lateral state (playerX, road-width units). Factor 0.045 of
// buffer width per unit is ~8x subtler than the panorama's 0.35 factor,
// matching the vast distance of the sky. Applied identically to every
// star and the moon, so relative geometry never changes.
inline int celestialOffsetPx(double playerX, int width)
{
    return int(std::round(-playerX * width * 0.045));
}

// Visibility fades following the atmospheric night factor.
inline double moonFade(double night)
{
    return qBound(0.0, (night - 0.25) / 0.5, 1.0);
}

inline double starFade(double night)
{
    return qBound(0.0, (night - 0.12) / 0.6, 1.0);
}


// Internal render-target size for a display target: short side exactly 180.
inline QSize bufferSizeFor(const QSizeF& target)
{
    if (target.width() <= 0 || target.height() <= 0)
        return { 1, 1 };
    const double aspect = target.width() / target.height();
    if (aspect < 1.0)
        return { kBufferShortSide, qMax(1, qRound(kBufferShortSide / aspect)) };
    return { qMax(1, qRound(kBufferShortSide * aspect)), kBufferShortSide };
}

// ---- Shared vehicle geometry (single source of truth) ----
// The placeholder car canvas is 240x152 px, viewed from behind. The body
// spans x 6..234, y 52..138; the cabin opening x 58..182, y 26..60; wheels
// reach y 148 (ground contact). Both the painted placeholder
// (NeonPlaceholders.cpp) and the renderer's lamps/beams derive every
// position from these constants, so painted lamps, glow anchors, driver,
// headlight origins and shadow always share one coordinate system and move
// together with sway/lean. Canvas x=120 is the vehicle centreline.
// The vehicle is treated as left-hand drive (documented assumption): the
// driver sits on the left side of the cabin, clear of the centre stripe.
inline constexpr int kCarCanvasW = 240;
inline constexpr int kCarCanvasH = 152;
inline constexpr double kCarCentreX = 120.0;
inline constexpr QRectF kCarBodyRect = { 6, 52, 228, 86 };
inline constexpr QRectF kCarCabinRect = { 56, 24, 128, 36 };
inline constexpr double kCarGroundY = 148.0;
// Driver (left-hand drive, horse-headed per current design): head 36x36
// centred at (88,30) -> x 70..106, clear of centreline (120) and centre
// stripe (104..136 in the legacy paint; GT paint differs); shoulders
// 52 wide centred at 88 -> x 62..114, seated across the cabin/body seam.
inline constexpr double kDriverSeatX = 88.0;
inline constexpr QRectF kDriverHeadRect = { 70, 12, 36, 36 };
inline constexpr QRectF kDriverShouldersRect = { 62, 44, 52, 20 };
// Rear lamps: four painted centres (symmetric pairs), radius 12, core 8.
inline constexpr double kRearLampCanvasXs[4] = { 38, 66, 174, 202 };
inline constexpr double kRearLampCanvasY = 101.0;
inline constexpr double kRearLampCanvasRadius = 12.0;
inline constexpr double kRearLampCoreCanvas = 8.0;
// Front lamps (headlight origins): front deck corners of the body (y = body
// top in this rear view), inset from the body sides.
inline constexpr double kFrontLampCanvasXs[2] = { 36, 204 };
inline constexpr double kFrontLampCanvasY = 52.0;

struct VehicleGeometry {
    double centreX = 0;        // buffer-space centreline x
    double groundY = 0;        // buffer-space wheel contact y
    QRectF body;
    QRectF cabin;
    QRectF driverHead;
    QRectF driverShoulders;
    QPointF rearLamps[4];
    double rearLampRadius = 0; // buffer-space radius (x scale)
    double rearLampCoreSize = 0;
    QPointF frontLamps[2];
};

// Maps canvas coordinates into buffer coordinates for a car drawn centred
// at carX with its top at carY and size carW x carH.
inline VehicleGeometry vehicleGeometryFor(double carX, double carY, double carW,
                                          double carH)
{
    const double sx = carW / double(kCarCanvasW);
    const double sy = carH / double(kCarCanvasH);
    auto px = [carX, carY, sx, sy](double cx, double cy) {
        return QPointF(carX + (cx - kCarCentreX) * sx, carY + cy * sy);
    };
    auto rect = [carX, carY, sx, sy](const QRectF& r) {
        return QRectF(carX + (r.x() - kCarCentreX) * sx, carY + r.y() * sy,
                      r.width() * sx, r.height() * sy);
    };
    VehicleGeometry g;
    g.centreX = carX;
    g.groundY = carY + kCarGroundY * sy;
    g.body = rect(kCarBodyRect);
    g.cabin = rect(kCarCabinRect);
    g.driverHead = rect(kDriverHeadRect);
    g.driverShoulders = rect(kDriverShouldersRect);
    for (int i = 0; i < 4; ++i)
        g.rearLamps[i] = px(kRearLampCanvasXs[i], kRearLampCanvasY);
    g.rearLampRadius = kRearLampCanvasRadius * sx;
    g.rearLampCoreSize = kRearLampCoreCanvas * sx;
    for (int i = 0; i < 2; ++i)
        g.frontLamps[i] = px(kFrontLampCanvasXs[i], kFrontLampCanvasY);
    return g;
}

// Headlights switch decisively: ON exactly when the atmospheric night
// level reaches 0.5. nightAt() is a 240 s cosine (0 at 0 s, 1 at 120 s,
// 0 at 240 s), so 0.5 is crossed at 60 s (evening) and 180 s (morning):
// headlights burn for the middle 120 s deep-night half of the cycle, just
// after the evening dusk peak (night 0.16). The transition is binary â€”
// no temporal fade in either direction, and both lamps switch together.
inline constexpr double kHeadlightsOnNightThreshold = 0.5;
inline bool headlightsActive(qint64 elapsedMs)
{
    // Epsilon absorbs float error at the exact crossing (cos(pi/2) != 0),
    // so the state at the crossing instant itself is deterministically ON.
    return nightAt(elapsedMs) >= kHeadlightsOnNightThreshold - 1e-9;
}

// One projected road span in buffer pixels (near edge yBottom, far edge
// yTop), with interpolated left/right road edges. Matches the renderer's
// segment projection.
struct RoadSpan {
    double yTop = 0;
    double yBottom = 0;
    double leftTop = 0;
    double rightTop = 0;
    double leftBottom = 0;
    double rightBottom = 0;
};

// Interpolated road edges at buffer row y. Spans are ordered near -> far.
inline bool roadEdgesAt(const QList<RoadSpan>& spans, double y, double* left, double* right)
{
    for (const RoadSpan& s : spans) {
        if (y >= s.yTop && y <= s.yBottom) {
            const double span = qMax(1.0, s.yBottom - s.yTop);
            const double t = (y - s.yTop) / span;
            *left = s.leftTop + (s.leftBottom - s.leftTop) * t;
            *right = s.rightTop + (s.rightBottom - s.rightTop) * t;
            return true;
        }
    }
    return false;
}

struct BeamInterval {
    int y = 0;
    double x0 = 0;
    double x1 = 0;
    double strength = 0.0;  // 0..1 peak alpha factor (distance falloff)
};

// Builds the headlight beam as per-row intervals from the two physical
// front-lamp sources. Each beam starts at its lamp and bends to follow
// the road centre (lateral offset 0.38 of the road half-width at the far
// end), widening with distance and clipped to the road corridor, so the
// light pool lies on the road surface in straights and curves alike and
// never spills onto sky or scenery. Strength falls off with distance.
// `silhouette` is the vehicle's screen-space bounding region (body +
// driver head): beam intervals are subtracted from it on overlapping
// rows, so light can never fall on the driver/cockpit â€” the pool is
// occluded by the vehicle itself, as in reality. An empty rect disables
// the subtraction (used by unit tests of the pure beam shape).
inline QList<BeamInterval> headlightBeamIntervals(double srcLX, double srcRX, double srcY,
                                                  const QList<RoadSpan>& road, int farY,
                                                  const QRectF& silhouette = QRectF())
{
    QList<BeamInterval> out;
    const int nearY = int(srcY);
    if (nearY <= farY)
        return out;
    double farLeft = 0.0, farRight = 0.0;
    if (!roadEdgesAt(road, farY, &farLeft, &farRight))
        return out;
    const double farCentre = (farLeft + farRight) * 0.5;
    const double farHalf = qMax(1.0, (farRight - farLeft) * 0.5);
    (void)farCentre;
    (void)farHalf;

    for (int y = farY; y < nearY; ++y) {
        double left = 0.0, right = 0.0;
        if (!roadEdgesAt(road, y, &left, &right))
            continue;
        const double centre0 = (left + right) * 0.5;
        const double halfRoad = qMax(1.0, (right - left) * 0.5);
        const double u = double(nearY - y) / double(nearY - farY);  // 0 near, 1 far
        // Falls smoothly to zero at the far (vanishing) end: no cutoff line.
        const double strength = std::pow(1.0 - u, 1.15);
        QList<BeamInterval> row;
        for (int side = -1; side <= 1; side += 2) {
            const double srcX = side < 0 ? srcLX : srcRX;
            // Beam axis blends from the physical lamp toward the road
            // centreline offset, following curves as distance grows.
            const double roadCentreX = centre0 + side * halfRoad * 0.38;
            const double centre = srcX + (roadCentreX - srcX) * std::pow(u, 0.7);
            // Width grows with distance and tracks the projected road
            // width at this row (wide near the car, narrow at horizon);
            // the two pools overlap into one continuous light pool.
            const double halfW =
                qMax(2.0, halfRoad * (0.30 + 0.18 * u));
            double x0 = qMax(centre - halfW, left + 1.0);
            const double x1 = qMin(centre + halfW, right - 1.0);
            if (x1 <= x0)
                continue;
            if (!silhouette.isEmpty() && y >= silhouette.top() && y <= silhouette.bottom()) {
                if (x0 < silhouette.left()) {
                    const double cutX = qMin(x1, silhouette.left());
                    if (cutX > x0)
                        row.append({ y, x0, cutX, strength });
                }
                if (x1 > silhouette.right()) {
                    const double cutX = qMax(x0, silhouette.right());
                    if (x1 > cutX)
                        row.append({ y, cutX, x1, strength });
                }
            } else {
                row.append({ y, x0, x1, strength });
            }
        }
        // Merge overlapping intervals on this row (beam overlap far away).
        out += row;
    }
    return out;
}

} // namespace kaeru::neon
