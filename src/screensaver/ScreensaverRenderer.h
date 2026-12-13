// Kaeru — screensaver renderer contract and settings descriptors.
// Renderers are pure presentation units: they receive elapsed milliseconds
// from the host and never read a clock, know about windows/screens, or touch
// power management. Implementations live in kaeru_screensaver (QtGui only).
#pragma once
#include <QColor>
#include <QList>
#include <QObject>
#include <QPainter>
#include <QRectF>
#include <QString>
#include <QVariantMap>
#include <utility>

namespace kaeru {

struct ColorSpec {
    QString id;    // stable catalogue id, e.g. "blue"
    QString name;  // user-visible label
    QColor color;  // solid colour value
};

// One customization option declared by a renderer. The management page
// builds controls from these descriptions; no per-screensaver settings UI
// is hardcoded anywhere.
struct SettingSpec {
    enum class Type { Bool, Int, Double, Choice, ColorExclusionList };

    QString key;                             // config key, e.g. "holdSeconds"
    QString label;                           // user-visible label
    Type type = Type::Bool;
    QVariant deflt;                          // default when unset
    double minValue = 0.0;                   // Int/Double bounds (inclusive)
    double maxValue = 0.0;
    double step = 1.0;
    QList<QPair<QString, QString>> options;  // Choice: (id, label)
    QList<ColorSpec> colors;                 // ColorExclusionList catalogue
};

class ScreensaverRenderer {
public:
    virtual ~ScreensaverRenderer() = default;

    virtual QString id() const = 0;           // allow-list key, e.g. "color-shift"
    virtual QString displayName() const = 0;  // UI label
    virtual QString description() const = 0;  // UI description text

    virtual QList<SettingSpec> settingsSchema() const { return {}; }

    // Repair/clamp a configuration map. Must never throw and must always
    // return a map the renderer can run with (defensive against malformed
    // persisted or imported values). Unknown keys are dropped here.
    virtual QVariantMap validateConfig(const QVariantMap& config) const { return config; }

    // Begin a run. `assetDir` may be empty (built-in placeholders/content);
    // imported packages pass their installed resources directory.
    virtual void start(const QVariantMap& config, qint64 startEpochMs,
                       const QString& assetDir = QString())
    {
        Q_UNUSED(config)
        Q_UNUSED(startEpochMs)
        Q_UNUSED(assetDir)
    }
    virtual void stop() {}  // idempotent; release images/timers

    // Draw one frame. `elapsedMs` is supplied by the host (monotonic time
    // since this run's epoch); implementations must not read any clock.
    // Deterministic: same (config, elapsedMs, target) -> same frame.
    virtual void render(QPainter& painter, const QRectF& target, qint64 elapsedMs) const = 0;

    virtual bool animated() const = 0;  // false => host needs no timer
};

} // namespace kaeru
