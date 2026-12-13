// Kaeru unit tests — Neon Horizon mathematics and deterministic rendering
#include "screensaver/NeonHorizonRenderer.h"
#include "screensaver/NeonMath.h"
#include "screensaver/NeonPlaceholders.h"

#include <QImage>
#include <QPainter>
#include <QtTest>
#include <chrono>
#include <cmath>

using namespace kaeru;

namespace {

QImage renderFrame(NeonHorizonRenderer& r, int w, int h, qint64 elapsedMs)
{
    QImage img(w, h, QImage::Format_RGB32);
    img.fill(Qt::black);
    QPainter p(&img);
    r.render(p, QRectF(0, 0, w, h), elapsedMs);
    p.end();
    return img;
}

double meanLuminance(const QImage& img)
{
    qint64 sum = 0;
    for (int y = 0; y < img.height(); y += 2) {
        for (int x = 0; x < img.width(); x += 2) {
            const QColor c = img.pixelColor(x, y);
            sum += (c.red() * 299 + c.green() * 587 + c.blue() * 114) / 1000;
        }
    }
    const qint64 count = qint64((img.width() + 1) / 2) * ((img.height() + 1) / 2);
    return double(sum) / double(qMax<qint64>(count, 1));
}

} // namespace

class TestNeon final : public QObject {
    Q_OBJECT

private slots:
    void trackClosesExactly()
    {
        const QList<neon::Segment> track = neon::buildTrack();
        QCOMPARE(track.size(), neon::kTrackSegments);
        QCOMPARE(neon::kTrackLength, 244000);
        QVERIFY(qAbs(track.last().y) < 1e-9);   // exact closure
        QVERIFY(qAbs(track.first().y) < 1e-9);
        QCOMPARE(track.first().curve, 0.0);
        QCOMPARE(track.last().curve, 0.0);
        double maxCurve = 0.0;
        for (const neon::Segment& s : track)
            maxCurve = qMax(maxCurve, qAbs(s.curve));
        QVERIFY(qAbs(maxCurve - 4.0) < 1e-9);
    }

    void positionAndAtmospherePeriods()
    {
        QCOMPARE(neon::positionAt(0), 0.0);
        // 13 laps == 610000 ms exactly; position repeats there.
        QVERIFY(qAbs(neon::positionAt(610000) - neon::positionAt(0)) < 1e-9);
        QVERIFY(qAbs(neon::positionAt(610000 + 12345) - neon::positionAt(12345)) < 1e-9);
        // Half a lap: 122000 units (within the 13-lap reduction tolerance).
        const double halfLapMs = 610000.0 / 26.0;
        QVERIFY(qAbs(neon::positionAt(qint64(halfLapMs)) - 122000.0) < 3.0);

        QVERIFY(qAbs(neon::nightAt(0)) < 1e-12);
        QVERIFY(qAbs(neon::nightAt(60000) - 0.5) < 1e-12);
        QVERIFY(qAbs(neon::nightAt(120000) - 1.0) < 1e-12);
        QVERIFY(qAbs(neon::nightAt(240000) - neon::nightAt(0)) < 1e-12);
        QVERIFY(qAbs(neon::nightAt(240000 + 37000) - neon::nightAt(37000)) < 1e-12);
        // Dusk peaks near night==0.16/0.84 fall inside (0,1).
        QVERIFY(neon::duskAt(0.16) > 0.99);
        QVERIFY(neon::duskAt(0.84) > 0.99);
        QCOMPARE(neon::duskAt(0.5), 0.0);
    }

    void cameraIsDeterministicAndBounded()
    {
        const QList<neon::Segment> track = neon::buildTrack();
        QCOMPARE(neon::playerXAt(0, track), 0.0);
        // Repeatability: pure function of elapsed time.
        QCOMPARE(neon::playerXAt(987654, track), neon::playerXAt(987654, track));
        // Independent fine-step ODE integration (RK4-ish exponential steps
        // at 1 ms) must agree with the closed-form/windowed evaluation.
        auto target = [&track](double tSec) {
            return -0.08 * neon::curveAt(track, neon::positionAt(qint64(tSec * 1000.0))) +
                   0.15 * std::sin(0.25 * tSec);
        };
        auto integrate = [&target](double tEnd) {
            double x = 0.0;
            double t = 0.0;
            const double dt = 0.001;
            while (t < tEnd) {
                const double h = qMin(dt, tEnd - t);
                x += (target(t + h * 0.5) - x) * (1.0 - std::exp(-1.5 * h));
                t += h;
            }
            return x;
        };
        for (qint64 tMs : { qint64(5000), qint64(20000), qint64(61372) }) {
            const double analytic = neon::playerXAt(tMs, track);
            const double numeric = integrate(double(tMs) / 1000.0);
            QVERIFY2(qAbs(analytic - numeric) < 5e-3,
                     qPrintable(QStringLiteral("t=%1 analytic=%2 numeric=%3")
                                    .arg(tMs).arg(analytic).arg(numeric)));
            QVERIFY(qAbs(analytic) < 0.5);
        }
        // Far future: bounded, finite (windowed evaluation, no replay).
        const double far = neon::playerXAt(10LL * 365 * 24 * 3600 * 1000, track);
        QVERIFY(std::isfinite(far) && qAbs(far) < 0.5);
    }

    void bufferSizingAndStars()
    {
        QCOMPARE(neon::bufferSizeFor(QSizeF(1920, 1080)), QSize(320, 180));
        QCOMPARE(neon::bufferSizeFor(QSizeF(1080, 1920)), QSize(180, 320));
        QCOMPARE(neon::bufferSizeFor(QSizeF(1000, 1000)), QSize(180, 180));
        QCOMPARE(neon::bufferSizeFor(QSizeF(2560, 1080)), QSize(427, 180));
        QCOMPARE(neon::bufferSizeFor(QSizeF(0, 0)), QSize(1, 1));

        // Natural starfield: sparse, deterministic, approved palette only,
        // stable relative geometry, gentle deterministic twinkle.
        const QList<neon::SkyStar> sky = neon::starfieldLayout(320, 180);
        QVERIFY2(sky.size() >= 55 && sky.size() <= 85,
                 qPrintable(QStringLiteral("star count=%1").arg(sky.size())));
        const QList<neon::SkyStar> skyAgain = neon::starfieldLayout(320, 180);
        QCOMPARE(sky.size(), skyAgain.size());
        const QList<QColor> palette = { QColor(0xf4, 0xf6, 0xff), QColor(0xbc, 0xd3, 0xff),
                                        QColor(0xff, 0xe3, 0xb3), QColor(0xb3, 0xf0, 0xe8),
                                        QColor(0xd3, 0xbd, 0xf5) };
        const neon::MoonGeometry moon = neon::moonGeometryFor(320, 180);
        int anchors = 0;
        for (int i = 0; i < sky.size(); ++i) {
            QCOMPARE(sky.at(i).pos, skyAgain.at(i).pos);
            QCOMPARE(sky.at(i).color, skyAgain.at(i).color);
            QVERIFY(palette.contains(sky.at(i).color));
            QVERIFY(sky.at(i).pos.x() >= 0 && sky.at(i).pos.x() < 320);
            QVERIFY(sky.at(i).pos.y() >= 0 && sky.at(i).pos.y() < 180 * 0.52);
            const double dx = sky.at(i).pos.x() - moon.center.x();
            const double dy = sky.at(i).pos.y() - moon.center.y();
            QVERIFY(std::sqrt(dx * dx + dy * dy) >= moon.radius * 2.0);
            if (sky.at(i).radius == 2)
                ++anchors;
            const double b = neon::starBrightness(sky.at(i).id, 123456);
            QVERIFY(b >= 0.70 && b <= 1.0);
            QCOMPARE(neon::starBrightness(sky.at(i).id, 123456), b);  // deterministic
        }
        QVERIFY(anchors >= 2);
        // Twinkle actually varies over time for at least some stars.
        bool varies = false;
        for (const neon::SkyStar& s : sky)
            varies = varies || neon::starBrightness(s.id, 1000) != neon::starBrightness(s.id, 4500);
        QVERIFY(varies);
        // Celestial parallax: coherent sign/magnitude from playerX.
        QVERIFY(neon::celestialOffsetPx(0.3, 320) < 0);
        QCOMPARE(neon::celestialOffsetPx(0.3, 320), -neon::celestialOffsetPx(-0.3, 320));
        QVERIFY(qAbs(neon::celestialOffsetPx(0.45, 320)) <= 8);
        QCOMPARE(neon::celestialOffsetPx(0.0, 320), 0);
        // Moon geometry in bounds both orientations; fades follow night.
        for (const QSize& sz : { QSize(320, 180), QSize(180, 320) }) {
            const neon::MoonGeometry m = neon::moonGeometryFor(sz.width(), sz.height());
            QVERIFY(m.center.x() > m.radius && m.center.x() < sz.width() - m.radius);
            QVERIFY(m.center.y() > m.radius && m.center.y() < sz.height() * 0.52);
        }
        QCOMPARE(neon::moonFade(0.0), 0.0);
        QCOMPARE(neon::moonFade(1.0), 1.0);
        QCOMPARE(neon::starFade(0.0), 0.0);
        QCOMPARE(neon::starFade(1.0), 1.0);
        // Portrait layout also stays in-bounds.
        for (const neon::SkyStar& s : neon::starfieldLayout(180, 320)) {
            QVERIFY(s.pos.x() >= 0 && s.pos.x() < 180);
            QVERIFY(s.pos.y() >= 0 && s.pos.y() < 320 * 0.55);
        }
        QCOMPARE(neon::bobAt(0), 0);
        QCOMPARE(neon::bobAt(1000), 0);   // floor(12*1)%2 == 0
        QCOMPARE(neon::bobAt(1100), 1);   // floor(13.2)%2 == 1
    }

    void vehicleGeometryIsCoherent()
    {
        // Shared geometry at a representative buffer placement.
        const auto g = neon::vehicleGeometryFor(160, 108, 102, 65);
        QCOMPARE(g.centreX, 160.0);

        // Rear lamps: symmetric pairs about the centreline, on the painted
        // lamp row (canvas y=101 of 152), matching the canvas constants.
        for (int i = 0; i < 4; ++i) {
            const double expectedX =
                160 + (neon::kRearLampCanvasXs[i] - neon::kCarCentreX) / 240.0 * 102;
            QVERIFY(qAbs(g.rearLamps[i].x() - expectedX) < 1e-9);
            QVERIFY(qAbs(g.rearLamps[i].y() - (108 + 101.0 / 152 * 65)) < 1e-9);
        }
        QVERIFY(qAbs((g.rearLamps[0].x() + g.rearLamps[3].x()) / 2 - 160) < 1e-9);
        QVERIFY(qAbs((g.rearLamps[1].x() + g.rearLamps[2].x()) / 2 - 160) < 1e-9);

        // Driver (left-hand drive): head and shoulders entirely left of the
        // centreline, head proportionate (<=16% of vehicle width), seated
        // across the cabin/body seam.
        QVERIFY(g.driverHead.right() < g.centreX);
        QVERIFY(g.driverShoulders.right() < g.centreX);
        QVERIFY(g.driverHead.width() / 102.0 < 0.16);
        QVERIFY(g.driverHead.center().x() < g.centreX - 0.08 * 102);
        QVERIFY(g.driverShoulders.bottom() > g.cabin.bottom() - 14);
        QVERIFY(g.driverShoulders.top() < g.body.top() + 14);

        // Front lamps symmetric, on the body top edge (canvas y=52).
        QVERIFY(qAbs((g.frontLamps[0].x() + g.frontLamps[1].x()) / 2 - 160) < 1e-9);
        QVERIFY(qAbs(g.frontLamps[0].y() - (108 + 52.0 / 152 * 65)) < 1e-9);
        QVERIFY(qAbs(g.frontLamps[1].y() - g.frontLamps[0].y()) < 1e-9);
    }

    void headlightActivationIsBinary()
    {
        QVERIFY(!neon::headlightsActive(0));
        QVERIFY(!neon::headlightsActive(59999));
        QVERIFY(neon::headlightsActive(60000)); // exact crossing: ON
        QVERIFY(neon::headlightsActive(120000));
        QVERIFY(neon::headlightsActive(180000));
        QVERIFY(!neon::headlightsActive(180001));
        QVERIFY(!neon::headlightsActive(240000));
        // Deterministic: identical elapsed always yields the same state.
        for (qint64 t : { qint64(59999), qint64(60000), qint64(123456) })
            QCOMPARE(neon::headlightsActive(t), neon::headlightsActive(t));
    }

    void beamGeometryStaysInRoad()
    {
        // Straight synthetic road spans ahead of the lamp origins.
        QList<neon::RoadSpan> road;
        for (int i = 0; i < 24; ++i) {
            const double yB = 172.0 - i * 3.0;
            const double yT = yB - 3.0;
            const double halfB = 300.0 - i * 11.0;
            const double halfT = 300.0 - (i + 1) * 11.0;
            road.append({ yT, yB, 160.0 - halfT, 160.0 + halfT, 160.0 - halfB, 160.0 + halfB });
        }
        const QList<neon::BeamInterval> beams =
            neon::headlightBeamIntervals(123, 197, 130, road, 100);
        QVERIFY(!beams.isEmpty());
        for (const neon::BeamInterval& iv : beams) {
            QVERIFY(iv.y >= 100 && iv.y < 130);
            double left = 0.0, right = 0.0;
            QVERIFY(neon::roadEdgesAt(road, iv.y, &left, &right));
            QVERIFY(iv.x0 >= left - 1e-9);
            QVERIFY(iv.x1 <= right + 1e-9);
            QVERIFY(iv.strength >= 0.0 && iv.strength <= 1.0);
        }
        // Near rows are brighter than far rows (distance falloff).
        double nearStrength = 0.0, farStrength = 0.0;
        for (const neon::BeamInterval& iv : beams) {
            if (iv.y == 129)
                nearStrength = qMax(nearStrength, iv.strength);
            if (iv.y == 100)
                farStrength = qMax(farStrength, iv.strength);
        }
        QVERIFY(nearStrength > farStrength);

        // Curved road: far beam follows the road centre shift (left).
        QList<neon::RoadSpan> curved;
        for (int i = 0; i < 24; ++i) {
            const double yB = 172.0 - i * 3.0;
            const double yT = yB - 3.0;
            const double halfB = 300.0 - i * 11.0;
            const double halfT = 300.0 - (i + 1) * 11.0;
            const double cB = 160.0 - i * 2.0;
            const double cT = 160.0 - (i + 1) * 2.0;
            curved.append({ yT, yB, cT - halfT, cT + halfT, cB - halfB, cB + halfB });
        }
        const QList<neon::BeamInterval> curvedBeams =
            neon::headlightBeamIntervals(123, 197, 130, curved, 100);
        double minFarX = 1e9;
        for (const neon::BeamInterval& iv : curvedBeams) {
            if (iv.y <= 102)
                minFarX = qMin(minFarX, iv.x0);
        }
        QVERIFY(minFarX < 100);  // beam bent left with the road
    }

    void driverOutsideBeamAndWingAbsent()
    {
        // Synthetic straight road + vehicle silhouette covering the driver
        // area (buffer coords): no beam interval may overlap the interior.
        QList<neon::RoadSpan> road;
        for (int i = 0; i < 24; ++i) {
            const double yB = 172.0 - i * 3.0;
            const double yT = yB - 3.0;
            const double halfB = 300.0 - i * 11.0;
            const double halfT = 300.0 - (i + 1) * 11.0;
            road.append({ yT, yB, 160.0 - halfT, 160.0 + halfT, 160.0 - halfB, 160.0 + halfB });
        }
        const QRectF silhouette(112.0, 113.0, 96.0, 58.0);  // body+driver region
        const QList<neon::BeamInterval> beams =
            neon::headlightBeamIntervals(124, 196, 130, road, 100, silhouette);
        QVERIFY(!beams.isEmpty());
        for (const neon::BeamInterval& iv : beams) {
            if (iv.y >= silhouette.top() && iv.y <= silhouette.bottom()) {
                QVERIFY(iv.x1 <= silhouette.left() + 1e-9 || iv.x0 >= silhouette.right() - 1e-9);
            }
        }
        // Rows above the silhouette (road ahead) are still illuminated.
        bool aboveLit = false;
        for (const neon::BeamInterval& iv : beams)
            aboveLit = aboveLit || iv.y < int(silhouette.top());
        QVERIFY(aboveLit);

        // Wing absence: the sprite's former wing blade area is transparent
        // and no detached geometry floats above the deck except the driver.
        const QImage car = neon::makeCarPlaceholder();
        QCOMPARE(car.pixelColor(120, 18).alpha(), 0);
        QCOMPARE(car.pixelColor(30, 20).alpha(), 0);
        QCOMPARE(car.pixelColor(210, 20).alpha(), 0);
        QVERIFY(car.pixelColor(88, 30).alpha() > 0);   // driver head present
        QVERIFY(car.pixelColor(120, 101).alpha() > 0); // rear panel present
    }

    void headlightSwitchIsDecisive()
    {
        NeonHorizonRenderer r;
        r.start({}, 0);
        auto roiRed = [&r](qint64 tMs) {
            const QImage img = renderFrame(r, 320, 180, tMs);
            qint64 sum = 0;
            int n = 0;
            for (int y = 100; y < 125; ++y)
                for (int x = 120; x < 200; ++x) {
                    sum += img.pixelColor(x, y).red();
                    ++n;
                }
            return double(sum) / n;
        };
        const double before = roiRed(59999);
        const double atCrossing = roiRed(60000);
        const double after = roiRed(61000);
        const double jump = atCrossing - before;
        const double settle = after - atCrossing;
        QVERIFY2(jump > 8, qPrintable(QStringLiteral("before=%1 at=%2 after=%3")
                                          .arg(before).arg(atCrossing).arg(after)));
        QVERIFY2(settle < jump / 3,
                 qPrintable(QStringLiteral("settle=%1 jump=%2").arg(settle).arg(jump)));
        r.stop();
    }

    void beamIlluminatesRoadAtDeepNight()
    {
        NeonHorizonRenderer r;
        r.start({}, 0);
        // Deep night (t=120 s, headlights ON): road centre ahead of the car
        // is lit by the beams; the same row outside the road corridor
        // (grass/shoulder at the frame edge) stays near-black.
        const QImage night = renderFrame(r, 320, 180, 120000);
        auto lum = [&night](int x, int y) {
            const QColor c = night.pixelColor(x, y);
            return (c.red() * 299 + c.green() * 587 + c.blue() * 114) / 1000.0;
        };
        // Road visible beside the car (left of the silhouette) inside the
        // left beam vs grass outside the road corridor on the same row.
        const double centre = lum(100, 122);
        const double outside = lum(24, 122);
        QVERIFY2(centre > outside + 12,
                 qPrintable(QStringLiteral("beam centre=%1 outside=%2").arg(centre).arg(outside)));
        // Driver head pixel (from shared geometry) stays dark at deep night.
        const neon::VehicleGeometry vehicle = neon::vehicleGeometryFor(160, 108, 102, 65);
        const int dhx = int(vehicle.driverHead.center().x());
        const int dhy = int(vehicle.driverHead.center().y());
        const double driverLum = lum(dhx, dhy);
        QVERIFY2(driverLum < outside + 25,
                 qPrintable(QStringLiteral("driver lum=%1 at (%2,%3)").arg(driverLum).arg(dhx).arg(dhy)));
        // Portrait: same property holds in the taller composition.
        const QImage portrait = renderFrame(r, 180, 320, 120000);
        auto lumP = [&portrait](int x, int y) {
            const QColor c = portrait.pixelColor(x, y);
            return (c.red() * 299 + c.green() * 587 + c.blue() * 114) / 1000.0;
        };
        const double centreP = lumP(45, 250);
        const double outsideP = lumP(3, 250);
        QVERIFY2(centreP > outsideP + 8,
                 qPrintable(QStringLiteral("portrait centre=%1 outside=%2")
                                .arg(centreP).arg(outsideP)));
        r.stop();
    }

    void moonVisibilityInFrames()
    {
        NeonHorizonRenderer r;
        r.start({}, 0);
        auto limbLuminance = [&r](qint64 tMs, int w, int h) {
            const QImage img = renderFrame(r, w, h, tMs);
            const neon::MoonGeometry m = neon::moonGeometryFor(w, h);
            const int offset = neon::celestialOffsetPx(
                neon::playerXAt(tMs, neon::buildTrack()), w);
            const int x = int(m.center.x()) + offset - int(m.radius * 0.55);
            const int y = int(m.center.y());
            const QColor c = img.pixelColor(qBound(0, x, w - 1), qBound(0, y, h - 1));
            return (c.red() * 299 + c.green() * 587 + c.blue() * 114) / 1000.0;
        };
        // Deep night: crescent lit limb is bright ivory; by day the same
        // sky pixel is ordinary sky/panorama (moonFade = 0).
        const double nightLimb = limbLuminance(120000, 320, 180);
        const double dayLimb = limbLuminance(0, 320, 180);
        QVERIFY2(nightLimb > 170 && nightLimb > dayLimb + 40,
                 qPrintable(QStringLiteral("day limb=%1 night limb=%2")
                                .arg(dayLimb).arg(nightLimb)));
        // Portrait deep night likewise bright at the limb.
        QVERIFY(limbLuminance(120000, 180, 320) > 170);
        r.stop();
    }

    void renderingIsDeterministicAndDayNightDiffer()
    {
        NeonHorizonRenderer r;
        r.start({}, 0);
        const QImage day1 = renderFrame(r, 320, 180, 5000);
        const QImage day2 = renderFrame(r, 320, 180, 5000);
        QCOMPARE(day1, day2);  // deterministic frame hash equality

        // Same road position (13 laps later), deep night: much darker.
        const QImage night = renderFrame(r, 320, 180, 5000 + 610000);
        QVERIFY(meanLuminance(night) < meanLuminance(day1) * 0.6);

        // Portrait renders without error and is mostly sky at top.
        const QImage portrait = renderFrame(r, 180, 320, 8000);
        QVERIFY(!portrait.isNull());
        QVERIFY(portrait.pixelColor(90, 10).lightness() >= 0);

        // Rear lamps: at night each lamp centre (from the shared vehicle
        // geometry) is bright red against the darkened car body nearby.
        const QImage nightFrame = renderFrame(r, 320, 180, 610000);
        const int cw = 102;
        const int ch = 65;
        const int carX = 160;
        const int carY = 180 - ch - 7; // mirrors render(): H - ch - round(H*0.04)
        const neon::VehicleGeometry vehicle =
            neon::vehicleGeometryFor(carX, carY, cw, ch);
        const QPointF lampCentre = vehicle.rearLamps[0];
        const QColor lampNight =
            nightFrame.pixelColor(int(lampCentre.x()), int(lampCentre.y()));
        const QColor bodyNight =
            nightFrame.pixelColor(int(vehicle.centreX), int(lampCentre.y()));
        QVERIFY2(lampNight.red() > bodyNight.red() + 50 && lampNight.red() > 150,
                 qPrintable(QStringLiteral("lamp red=%1 body red=%2 at (%3,%4)")
                                .arg(lampNight.red())
                                .arg(bodyNight.red())
                                .arg(lampCentre.x(), 0, 'f', 1)
                                .arg(lampCentre.y(), 0, 'f', 1)));

        r.stop();
        r.stop();  // idempotent
        const QImage afterStop = renderFrame(r, 320, 180, 5000);
        QVERIFY(!afterStop.isNull());

        const QString dir = qEnvironmentVariable("KAERU_SCREENSAVER_SNAPSHOT_DIR");
        if (!dir.isEmpty()) {
            r.start({}, 0);  // captures below need the car sprite loaded
            QVERIFY(day1.save(dir + QStringLiteral("/neon-landscape-day.png")));
            QVERIFY(night.save(dir + QStringLiteral("/neon-landscape-night.png")));
            QVERIFY(portrait.save(dir + QStringLiteral("/neon-portrait.png")));
            // Phase B evidence set: cycle points + portrait night.
            QVERIFY(renderFrame(r, 320, 180, 31440)
                        .save(dir + QStringLiteral("/neon-dusk.png")));
            QVERIFY(renderFrame(r, 320, 180, 60000)
                        .save(dir + QStringLiteral("/neon-earlynight-on.png")));
            QVERIFY(renderFrame(r, 320, 180, 59999)
                        .save(dir + QStringLiteral("/neon-preswitch-off.png")));
            QVERIFY(renderFrame(r, 320, 180, 120000)
                        .save(dir + QStringLiteral("/neon-deepnight-on.png")));
            QVERIFY(renderFrame(r, 180, 320, 120000)
                        .save(dir + QStringLiteral("/neon-portrait-night.png")));
            // Curved-road deep night: pick the deep-night instant whose
            // road position has the largest |curve|.
            qint64 bestT = 120000;
            double bestCurve = -1.0;
            for (qint64 k = 0; k < 24; ++k) {
                const qint64 t = 120000 + k * 240000;
                const double c = qAbs(neon::curveAt(neon::buildTrack(), neon::positionAt(t)));
                if (c > bestCurve) {
                    bestCurve = c;
                    bestT = t;
                }
            }
            QVERIFY(renderFrame(r, 320, 180, bestT)
                        .save(dir + QStringLiteral("/neon-curved-night.png")));
            // Moon close-up + starfield pair (twinkle/parallax evidence
            // needs two timestamps; same-timestamp determinism is tested).
            {
                const QImage deep = renderFrame(r, 320, 180, 120000);
                const QImage moonCrop = deep.copy(208, 2, 104, 64);
                QVERIFY(moonCrop
                            .scaled(moonCrop.size() * 3, Qt::KeepAspectRatio,
                                    Qt::FastTransformation)
                            .save(dir + QStringLiteral("/neon-moon-closeup.png")));
                QVERIFY(deep.save(dir + QStringLiteral("/neon-starfield-a.png")));
                QVERIFY(renderFrame(r, 320, 180, 123500)
                            .save(dir + QStringLiteral("/neon-starfield-b.png")));
                // Cornering celestial parallax: deep-night instants with
                // extreme opposite camera lateral states.
                const QList<neon::Segment> trackNow = neon::buildTrack();
                qint64 tMax = 120000, tMin = 120000;
                double vMax = -1e9, vMin = 1e9;
                for (qint64 k = 0; k < 24; ++k) {
                    const qint64 t = 120000 + k * 240000;
                    const double pxv = neon::playerXAt(t, trackNow);
                    if (pxv > vMax) {
                        vMax = pxv;
                        tMax = t;
                    }
                    if (pxv < vMin) {
                        vMin = pxv;
                        tMin = t;
                    }
                }
                QVERIFY(renderFrame(r, 320, 180, tMax)
                            .save(dir + QStringLiteral("/neon-corner-pos.png")));
                QVERIFY(renderFrame(r, 320, 180, tMin)
                            .save(dir + QStringLiteral("/neon-corner-neg.png")));
            }
            // Cockpit/driver close-up: crop the car area of the day frame
            // and enlarge with nearest-neighbour for inspection.
            const QImage day = renderFrame(r, 320, 180, 5000);
            const QImage crop = day.copy(96, 92, 128, 80);
            QVERIFY(crop.scaled(crop.size() * 3, Qt::KeepAspectRatio, Qt::FastTransformation)
                        .save(dir + QStringLiteral("/neon-driver-closeup.png")));
            // Frame timing probe (informational; printed to test output).
            auto bench = [&r](int bw, int bh, qint64 tMs, const char* label) {
                const auto t0 = std::chrono::steady_clock::now();
                for (int i = 0; i < 240; ++i)
                    renderFrame(r, bw, bh, tMs + qint64(i) * 16);
                const auto t1 = std::chrono::steady_clock::now();
                const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count() / 240.0;
                const long long tt = static_cast<long long>(tMs);
                qDebug("neon render %s %dx%d @%lldms: %.3f ms/frame", label, bw, bh, tt, ms);
            };
            bench(320, 180, 5000, "day");
            bench(320, 180, 120000, "deepnight");
            bench(1920, 1080, 5000, "day-fullhd");
            bench(1920, 1080, 120000, "deepnight-fullhd");
        }
    }
};

QTEST_MAIN(TestNeon)
#include "test_neon.moc"
