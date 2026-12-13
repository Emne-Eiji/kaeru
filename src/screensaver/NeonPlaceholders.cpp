#include "NeonPlaceholders.h"
#include "NeonMath.h"

#include <QPainter>
#include <QPainterPath>

namespace kaeru::neon {

QImage makeCarPlaceholder()
{
    // Original fictional open-top GT prototype (dark bodywork, broad rear
    // stance, large rear wing, deep side intakes, diffuser, four round
    // rear lamps) with a horse-headed racing driver. Drawn procedurally
    // from the shared canvas geometry in NeonMath.h so painted lamps,
    // headlight origins, driver and shadow always align. No external
    // artwork or vehicle branding is used.
    QImage img(240, 152, QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QColor bodyMid(0x32, 0x3a, 0x56);
    const QColor bodyDark(0x25, 0x2a, 0x3f);
    const QColor deckHi(0x45, 0x4f, 0x74);
    const QColor panel(0x19, 0x1d, 0x2b);
    const QColor intake(0x0b, 0x0d, 0x16);
    const QColor nearBlack(0x10, 0x0d, 0x18);
    const QColor coral(0xff, 0x6f, 0x61);
    const auto poly = [&p](const QList<QPointF>& pts, const QColor& fill) {
        QPainterPath path;
        bool first = true;
        for (const QPointF& pt : pts) {
            if (first)
                path.moveTo(pt);
            else
                path.lineTo(pt);
            first = false;
        }
        path.closeSubpath();
        p.fillPath(path, fill);
    };

    p.setPen(Qt::NoPen);
    // Rear wheels.
    p.setBrush(nearBlack);
    p.drawRoundedRect(QRectF(6, 100, 32, 48), 7, 7);
    p.drawRoundedRect(QRectF(202, 100, 32, 48), 7, 7);
    p.setBrush(QColor(0x1e, 0x1a, 0x2c));
    p.fillRect(QRectF(10, 106, 5, 38), QColor(0x1e, 0x1a, 0x2c));
    p.fillRect(QRectF(225, 106, 5, 38), QColor(0x1e, 0x1a, 0x2c));
    // Diffuser.
    poly({ { 86, 118 }, { 154, 118 }, { 150, 148 }, { 90, 148 } }, QColor(0x0d, 0x10, 0x19));
    p.setPen(QPen(QColor(0x2c, 0x33, 0x4d), 3));
    for (double fx : { 100.0, 112.0, 120.0, 128.0, 140.0 })
        p.drawLine(QPointF(fx, 122), QPointF(fx, 146));
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0xc0, 0x16, 0x26));
    p.fillRect(QRectF(90, 124, 10, 6), QColor(0xc0, 0x16, 0x26));
    p.fillRect(QRectF(140, 124, 10, 6), QColor(0xc0, 0x16, 0x26));

    // Main body with muscular rear shoulders.
    poly({ { 24, 138 }, { 10, 112 }, { 8, 92 }, { 20, 68 }, { 44, 56 }, { 72, 52 },
           { 168, 52 }, { 196, 56 }, { 220, 68 }, { 232, 92 }, { 230, 112 }, { 216, 138 } },
         bodyMid);
    poly({ { 44, 56 }, { 196, 56 }, { 206, 66 }, { 34, 66 } }, deckHi);
    poly({ { 20, 68 }, { 44, 56 }, { 58, 62 }, { 38, 94 }, { 24, 96 } }, bodyDark);
    poly({ { 220, 68 }, { 196, 56 }, { 182, 62 }, { 202, 94 }, { 216, 96 } }, bodyDark);
    // Deep side air intakes.
    poly({ { 14, 78 }, { 42, 74 }, { 38, 98 }, { 16, 100 } }, intake);
    poly({ { 226, 78 }, { 198, 74 }, { 202, 98 }, { 224, 100 } }, intake);
    p.setPen(QPen(coral, 2));
    p.drawLine(QPointF(15, 79), QPointF(41, 75));
    p.drawLine(QPointF(225, 79), QPointF(199, 75));
    p.setPen(Qt::NoPen);
    // Rear panel.
    p.setBrush(panel);
    p.drawRoundedRect(QRectF(48, 72, 144, 28), 5, 5);
    p.setPen(QPen(deckHi, 2));
    p.drawLine(QPointF(52, 75), QPointF(188, 75));
    p.setPen(Qt::NoPen);

    // Cockpit opening + windscreen lip + mirrors.
    p.setBrush(QColor(0x12, 0x10, 0x1c));
    p.drawRoundedRect(kCarCabinRect, 12, 12);
    p.setBrush(QColor(0x1e, 0x18, 0x30));
    p.drawRoundedRect(kCarCabinRect.adjusted(6, 3, -6, -3), 9, 9);
    QColor glass(0x6f, 0xb7, 0xd6);
    glass.setAlpha(110);
    poly({ { 84, 30 }, { 156, 30 }, { 152, 36 }, { 88, 36 } }, glass);
    p.setPen(QPen(nearBlack, 3));
    p.drawLine(QPointF(66, 34), QPointF(58, 28));
    p.drawLine(QPointF(174, 34), QPointF(182, 28));
    p.setPen(Qt::NoPen);
    p.setBrush(bodyMid);
    p.drawRoundedRect(QRectF(48, 24, 14, 9), 2, 2);
    p.drawRoundedRect(QRectF(178, 24, 14, 9), 2, 2);

    // Front headlight pods at the deck corners (beam origins).
    for (double cx : kFrontLampCanvasXs) {
        p.setBrush(QColor(0x14, 0x18, 0x26));
        p.drawRoundedRect(QRectF(cx - 14, 44, 28, 12), 4, 4);
        p.setBrush(QColor(0xff, 0xe9, 0xb0));
        p.drawEllipse(QRectF(cx - 9, 48, 18, 9));
        p.setBrush(QColor(0xff, 0xf6, 0xd8));
        p.drawEllipse(QRectF(cx - 3, 50, 6, 5));
    }

    // Exhausts.
    for (double cx : { 111.0, 129.0 }) {
        p.setBrush(QColor(0x9a, 0xa3, 0xb5));
        p.drawEllipse(QRectF(cx - 5, 113, 10, 10));
        p.setBrush(QColor(0x22, 0x24, 0x2e));
        p.drawEllipse(QRectF(cx - 2.5, 115.5, 5, 5));
    }

    // Four round rear lamps at the shared-geometry centres: dark housing,
    // red lens, bright upper-left facet. Night glow/core anchors in the
    // renderer derive from the same constants.
    for (double cx : kRearLampCanvasXs) {
        const double cy = kRearLampCanvasY;
        const double rHousing = kRearLampCanvasRadius * 1.18;
        const double r = kRearLampCanvasRadius;
        p.setBrush(QColor(0x0c, 0x0a, 0x12));
        p.drawEllipse(QRectF(cx - rHousing, cy - rHousing, rHousing * 2, rHousing * 2));
        p.setBrush(QColor(0xc0, 0x16, 0x26));
        p.drawEllipse(QRectF(cx - r, cy - r, r * 2, r * 2));
        p.setBrush(QColor(0xff, 0x6b, 0x74));
        p.drawEllipse(QRectF(cx - r * 0.45, cy - r * 0.55, r * 0.7, r * 0.7));
    }

    // ---- Horse-headed driver (left seat, x=88) in a racing suit ----
    const QColor suit(0x22, 0x40, 0x6e);
    const QColor suitDark(0x1a, 0x30, 0x56);
    // Shoulders / torso (shared geometry rect).
    p.setBrush(suit);
    p.drawRoundedRect(kDriverShouldersRect, 8, 8);
    p.setBrush(suitDark);
    p.fillRect(QRectF(kDriverShouldersRect.x(), kDriverShouldersRect.y(),
                      kDriverShouldersRect.width(), 6),
               suitDark);
    p.setBrush(coral);
    p.fillRect(QRectF(kDriverShouldersRect.x() + 4, kDriverShouldersRect.y() + 10,
                      kDriverShouldersRect.width() - 8, 4),
               coral);
    // Arms reaching forward to the wheel.
    p.setPen(QPen(suit, 7));
    p.drawLine(QPointF(70, 48), QPointF(76, 36));
    p.drawLine(QPointF(106, 48), QPointF(100, 36));
    p.setPen(Qt::NoPen);
    p.setBrush(nearBlack);
    p.drawEllipse(QRectF(72, 32, 8, 7));
    p.drawEllipse(QRectF(96, 32, 8, 7));
    // Steering wheel rim ahead of the driver.
    p.setPen(QPen(nearBlack, 3));
    p.drawEllipse(QRectF(68, 26, 40, 20));
    p.setPen(Qt::NoPen);
    // Neck.
    p.setBrush(QColor(0x8a, 0x5a, 0x33));
    p.fillRect(QRectF(kDriverSeatX - 6, 36, 12, 12), QColor(0x8a, 0x5a, 0x33));
    // Ears (rear view: two upright triangles at the poll).
    const QColor horse(0x8a, 0x5a, 0x33);
    poly({ { 66, 4 }, { 80, 10 }, { 72, 18 } }, horse);
    poly({ { 110, 4 }, { 96, 10 }, { 104, 18 } }, horse);
    poly({ { 69, 8 }, { 77, 11 }, { 73, 16 } }, QColor(0xd9, 0xa0, 0xa0));
    poly({ { 107, 8 }, { 99, 11 }, { 103, 16 } }, QColor(0xd9, 0xa0, 0xa0));
    // Head: poll (top) narrowing, cheeks/jaw below (facing forward/away).
    poly({ { 88, 14 }, { 76, 20 }, { 72, 30 }, { 70, 40 }, { 76, 48 }, { 84, 52 },
           { 92, 52 }, { 100, 48 }, { 106, 40 }, { 104, 30 }, { 100, 20 } },
         horse);
    // Cheek highlights.
    poly({ { 74, 30 }, { 72, 40 }, { 77, 47 }, { 79, 36 } }, QColor(0xa8, 0x72, 0x44));
    poly({ { 102, 30 }, { 104, 40 }, { 99, 47 }, { 97, 36 } }, QColor(0xa8, 0x72, 0x44));
    // Mane strip down the centre back of the neck.
    poly({ { 84, 14 }, { 92, 14 }, { 94, 30 }, { 95, 52 }, { 81, 52 }, { 82, 30 } },
         QColor(0x33, 0x20, 0x0f));
    // Foreshortened muzzle tip beyond the poll.
    p.setBrush(QColor(0xca, 0xa0, 0x6a));
    p.drawEllipse(QRectF(79.5, 6, 17, 11));
    p.setBrush(QColor(0x5a, 0x3a, 0x22));
    p.drawEllipse(QRectF(84, 9, 3, 3));
    p.drawEllipse(QRectF(89, 9, 3, 3));
    return img;
}

QImage makePanoramaPlaceholder()
{
    QImage img(640, 360, QImage::Format_RGB32);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);

    QLinearGradient sky(0, 0, 0, 250);
    sky.setColorAt(0.0, QColor(0x3b, 0x1f, 0x5c));
    sky.setColorAt(0.6, QColor(0xd6, 0x33, 0x6c));
    sky.setColorAt(1.0, QColor(0xff, 0xc8, 0x57));
    p.fillRect(0, 0, 640, 250, sky);
    // Sea.
    p.fillRect(0, 250, 640, 110, QColor(0x12, 0xb5, 0xa5));
    p.setPen(QColor(0xff, 0xe3, 0x8a));
    for (int i = 0; i < 26; ++i) {
        const int y = 258 + (i * 37) % 95;
        const int x = (i * 83) % 600;
        p.drawLine(x, y, x + 14 + (i % 3) * 7, y);
    }
    // Clouds (flat-bottom puffs).
    const QColor cloudColor(0xff, 0xd9, 0x7a);
    p.setPen(Qt::NoPen);
    p.setBrush(cloudColor);
    auto cloud = [&p, cloudColor](int x, int y, int w) {
        p.drawEllipse(QRectF(x, y, w * 0.45, 14));
        p.drawEllipse(QRectF(x + w * 0.3, y - 8, w * 0.4, 20));
        p.fillRect(QRectF(x, y + 8, w, 7), cloudColor);
    };
    cloud(20, 120, 110);
    cloud(210, 88, 80);
    cloud(430, 140, 130);
    cloud(120, 170, 70);
    cloud(520, 100, 90);
    // Mountain / city silhouette along the horizon.
    QPainterPath mountains;
    mountains.moveTo(0, 250);
    const int peaks[] = { 30, 70, 45, 95, 60, 25, 80, 40, 65, 30, 55, 85, 45 };
    int mx = 0;
    for (int i = 0; i < 13; ++i) {
        mountains.lineTo(mx + 24, 250 - peaks[i]);
        mx += 49;
    }
    mountains.lineTo(640, 250);
    mountains.closeSubpath();
    p.fillPath(mountains, QColor(0x4a, 0x2c, 0x6b));
    p.setPen(QColor(0xff, 0xf3, 0xe0));
    for (int i = 0; i < 30; ++i)
        p.drawPoint(20 + (i * 61) % 600, 246);
    return img;
}

QImage makePalmPlaceholder()
{
    QImage img(140, 280, QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);

    // Curved trunk.
    QPainterPath trunk;
    trunk.moveTo(86, 278);
    trunk.cubicTo(70, 200, 62, 150, 74, 78);
    p.setPen(QPen(QColor(0x8a, 0x4a, 0x2b), 9));
    p.drawPath(trunk);
    // Fronds.
    p.setPen(QPen(QColor(0x2e, 0x8b, 0x57), 6));
    const QPointF crown(74, 74);
    const QPointF tips[] = { { 8, 38 }, { 22, 14 }, { 66, 4 }, { 112, 10 }, { 134, 42 },
                             { 126, 84 }, { 34, 96 }, { 100, 104 } };
    for (const QPointF& tip : tips) {
        QPainterPath frond;
        frond.moveTo(crown);
        frond.quadTo(crown.x() + (tip.x() - crown.x()) * 0.5,
                     crown.y() + (tip.y() - crown.y()) * 0.5 - 18, tip.x(), tip.y());
        p.drawPath(frond);
    }
    return img;
}

QImage makeLighthousePlaceholder()
{
    QImage img(140, 280, QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);

    // Rocky base.
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0x6b, 0x3a, 0x54));
    QPainterPath rocks;
    rocks.moveTo(6, 278);
    rocks.lineTo(26, 238);
    rocks.lineTo(58, 248);
    rocks.lineTo(84, 232);
    rocks.lineTo(116, 246);
    rocks.lineTo(134, 278);
    rocks.closeSubpath();
    p.fillPath(rocks, QColor(0x6b, 0x3a, 0x54));

    // Tower with diagonal stripes (clipped trapezoid).
    QPainterPath tower;
    tower.moveTo(52, 238);
    tower.lineTo(60, 92);
    tower.lineTo(80, 92);
    tower.lineTo(88, 238);
    tower.closeSubpath();
    p.save();
    p.setClipPath(tower);
    p.fillRect(QRectF(40, 92, 60, 146), QColor(0xff, 0xf3, 0xe0));
    p.setBrush(QColor(0xe5, 0x3b, 0x3b));
    for (int i = 0; i < 4; ++i) {
        QPainterPath stripe;
        const int y = 104 + i * 36;
        stripe.moveTo(40, y);
        stripe.lineTo(100, y - 18);
        stripe.lineTo(100, y + 4);
        stripe.lineTo(40, y + 22);
        stripe.closeSubpath();
        p.fillPath(stripe, QColor(0xe5, 0x3b, 0x3b));
    }
    p.restore();
    // Lamp room + roof.
    p.setBrush(QColor(0x2a, 0x1a, 0x3e));
    p.fillRect(QRectF(54, 66, 32, 26), QColor(0x2a, 0x1a, 0x3e));
    p.setBrush(QColor(0xff, 0xd9, 0x57));
    p.fillRect(QRectF(58, 70, 24, 18), QColor(0xff, 0xd9, 0x57));
    p.setBrush(QColor(0xe5, 0x3b, 0x3b));
    QPainterPath roof;
    roof.moveTo(50, 66);
    roof.lineTo(70, 42);
    roof.lineTo(90, 66);
    roof.closeSubpath();
    p.fillPath(roof, QColor(0xe5, 0x3b, 0x3b));
    p.setPen(QColor(0x2a, 0x1a, 0x3e));
    p.drawLine(QPoint(70, 42), QPoint(70, 30));
    return img;
}

} // namespace kaeru::neon
