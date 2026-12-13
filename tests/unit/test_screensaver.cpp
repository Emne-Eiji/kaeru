// Kaeru unit tests — screensaver registry, Color Shift, Black Screen
#include "screensaver/BlackScreenRenderer.h"
#include "screensaver/ColorShiftRenderer.h"
#include "screensaver/ScreensaverRegistry.h"

#include <QImage>
#include <QPainter>
#include <QtTest>

using namespace kaeru;

namespace {

QColor renderPixel(ScreensaverRenderer& renderer, qint64 elapsedMs, int size = 64)
{
    QImage img(size, size, QImage::Format_RGB32);
    QPainter p(&img);
    renderer.render(p, img.rect(), elapsedMs);
    p.end();
    return img.pixelColor(size / 2, size / 2);
}

bool colorsClose(const QColor& a, const QColor& b, int tol = 2)
{
    return qAbs(a.red() - b.red()) <= tol && qAbs(a.green() - b.green()) <= tol &&
           qAbs(a.blue() - b.blue()) <= tol;
}

} // namespace

class TestScreensaver final : public QObject {
    Q_OBJECT

private slots:
    void registryAllowList()
    {
        QCOMPARE(ScreensaverRegistry::allowedIds().size(), 3);
        QVERIFY(ScreensaverRegistry::isAllowedId(QStringLiteral("neon-horizon")));
        QVERIFY(ScreensaverRegistry::isAllowedId(QStringLiteral("color-shift")));
        QVERIFY(ScreensaverRegistry::isAllowedId(QStringLiteral("black-screen")));
        QVERIFY(!ScreensaverRegistry::isAllowedId(QStringLiteral("unknown")));
        QVERIFY(!ScreensaverRegistry::isAllowedId(QString()));
        QVERIFY(ScreensaverRegistry::create(QStringLiteral("nope")) == nullptr);
        for (const QString& id : ScreensaverRegistry::allowedIds())
            QVERIFY(ScreensaverRegistry::create(id) != nullptr);
        QCOMPARE(ScreensaverRegistry::builtinInfos().size(), 3);
    }

    void colorShiftDefaultsAndClamps()
    {
        ColorShiftRenderer r;
        const QVariantMap valid = r.validateConfig({});
        QCOMPARE(valid.value(QStringLiteral("holdSeconds")).toDouble(), 5.0);
        QCOMPARE(valid.value(QStringLiteral("transition")).toString(), QStringLiteral("crossfade"));
        QCOMPARE(valid.value(QStringLiteral("transitionSeconds")).toDouble(), 1.0);
        QCOMPARE(valid.value(QStringLiteral("selectionMode")).toString(), QStringLiteral("random"));
        QVERIFY(valid.value(QStringLiteral("excludedColors")).toStringList().isEmpty());

        QVariantMap wild;
        wild.insert(QStringLiteral("holdSeconds"), 999.0);
        wild.insert(QStringLiteral("transitionSeconds"), -3.0);
        wild.insert(QStringLiteral("transition"), QStringLiteral("sparkle"));
        wild.insert(QStringLiteral("selectionMode"), QStringLiteral("shuffle-everything"));
        const QVariantMap clamped = r.validateConfig(wild);
        QCOMPARE(clamped.value(QStringLiteral("holdSeconds")).toDouble(), 60.0);
        QCOMPARE(clamped.value(QStringLiteral("transitionSeconds")).toDouble(), 1.0);
        QCOMPARE(clamped.value(QStringLiteral("transition")).toString(), QStringLiteral("crossfade"));
        QCOMPARE(clamped.value(QStringLiteral("selectionMode")).toString(), QStringLiteral("random"));
    }

    void colorShiftExclusions()
    {
        ColorShiftRenderer r;
        // Empty exclusion = everything eligible.
        QCOMPARE(ColorShiftRenderer::eligibleColorIds(r.validateConfig({})).size(),
                 ColorShiftRenderer::catalogue().size());
        // Excluding blue removes only blue.
        QVariantMap cfg;
        cfg.insert(QStringLiteral("excludedColors"), QStringList{ QStringLiteral("blue") });
        const QVariantMap valid = r.validateConfig(cfg);
        const QStringList eligible = ColorShiftRenderer::eligibleColorIds(valid);
        QVERIFY(!eligible.contains(QStringLiteral("blue")));
        QCOMPARE(eligible.size(), ColorShiftRenderer::catalogue().size() - 1);
        // Unknown ids dropped; duplicates deduped.
        cfg.insert(QStringLiteral("excludedColors"),
                   QStringList{ QStringLiteral("nope"), QStringLiteral("blue"), QStringLiteral("blue") });
        QCOMPARE(r.validateConfig(cfg).value(QStringLiteral("excludedColors")).toStringList(),
                 QStringList{ QStringLiteral("blue") });
        // All-excluded repairs to all-eligible.
        QStringList all;
        for (const ColorSpec& c : ColorShiftRenderer::catalogue())
            all.append(c.id);
        cfg.insert(QStringLiteral("excludedColors"), all);
        QVERIFY(r.validateConfig(cfg).value(QStringLiteral("excludedColors")).toStringList().isEmpty());
    }

    void colorShiftSequentialAndTransitions()
    {
        ColorShiftRenderer r;
        QVariantMap cfg;
        cfg.insert(QStringLiteral("selectionMode"), QStringLiteral("sequential"));
        cfg.insert(QStringLiteral("holdSeconds"), 2.0);
        cfg.insert(QStringLiteral("transitionSeconds"), 1.0);
        cfg.insert(QStringLiteral("transition"), QStringLiteral("crossfade"));
        r.start(r.validateConfig(cfg), 0);
        const QColor red = renderPixel(r, 0);
        QVERIFY(colorsClose(red, QColor(0xd9, 0x2b, 0x2b)));
        // Mid-crossfade (t=2.5s): halfway red->orange.
        const QColor mid = renderPixel(r, 2500);
        QVERIFY(mid.red() > red.red() - 5 && mid.green() > 60 && mid.green() < 110);
        // Next colour fully shown at t=3s (orange).
        QVERIFY(colorsClose(renderPixel(r, 3000), QColor(0xe8, 0x7c, 0x1e)));
        r.stop();

        // Fade-through-black midpoint is black.
        cfg.insert(QStringLiteral("transition"), QStringLiteral("fade-through-black"));
        r.start(r.validateConfig(cfg), 0);
        QVERIFY(colorsClose(renderPixel(r, 2500), QColor(0, 0, 0), 3));
        r.stop();

        // Cut: second colour appears exactly at hold boundary.
        cfg.insert(QStringLiteral("transition"), QStringLiteral("cut"));
        r.start(r.validateConfig(cfg), 0);
        QVERIFY(colorsClose(renderPixel(r, 1999), QColor(0xd9, 0x2b, 0x2b)));
        QVERIFY(colorsClose(renderPixel(r, 2000), QColor(0xe8, 0x7c, 0x1e)));
        r.stop();
    }

    void colorShiftRandomSeededAndNoRepeat()
    {
        QVariantMap cfg;
        cfg.insert(QStringLiteral("selectionMode"), QStringLiteral("random"));
        cfg.insert(QStringLiteral("holdSeconds"), 1.0);
        cfg.insert(QStringLiteral("transition"), QStringLiteral("cut"));

        ColorShiftRenderer a;
        a.setSeed(42);
        a.start(a.validateConfig(cfg), 0);
        ColorShiftRenderer b;
        b.setSeed(42);
        b.start(b.validateConfig(cfg), 0);

        QString previousName;
        for (int step = 0; step < 40; ++step) {
            const QColor ca = renderPixel(a, qint64(step) * 1000);
            const QColor cb = renderPixel(b, qint64(step) * 1000);
            QCOMPARE(ca, cb);  // deterministic with same seed
            // Colour must be a catalogue colour (name via rgb lookup).
            bool inCatalogue = false;
            for (const ColorSpec& spec : ColorShiftRenderer::catalogue())
                inCatalogue = inCatalogue || colorsClose(ca, spec.color, 0);
            QVERIFY(inCatalogue);
            const QString key = QString::number(ca.rgb());
            QVERIFY(key != previousName);  // no immediate repeats
            previousName = key;
        }
        a.stop();
        b.stop();
    }

    void blackScreenIsBlackAndStatic()
    {
        BlackScreenRenderer r;
        QVERIFY(!r.animated());
        QVERIFY(r.settingsSchema().isEmpty());
        r.start({}, 0);
        QCOMPARE(renderPixel(r, 0), QColor(0, 0, 0));
        QCOMPARE(renderPixel(r, 123456), QColor(0, 0, 0));
        r.stop();
        r.stop();  // idempotent
    }

    void snapshotsIfRequested()
    {
        const QString dir = qEnvironmentVariable("KAERU_SCREENSAVER_SNAPSHOT_DIR");
        if (dir.isEmpty())
            return;
        ColorShiftRenderer r;
        r.start(r.validateConfig({}), 0);
        QImage img(320, 180, QImage::Format_RGB32);
        QPainter p(&img);
        r.render(p, img.rect(), 0);
        p.end();
        QVERIFY(img.save(dir + QStringLiteral("/colorshift.png")));
        r.stop();
    }
};

QTEST_MAIN(TestScreensaver)
#include "test_screensaver.moc"
