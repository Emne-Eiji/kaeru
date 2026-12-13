// Kaeru — Color Shift renderer: solid colours and transitions only.
// Exclusion-only colour selection: an empty exclusion list means every
// catalogue colour is eligible (no allow-list). All-excluded persisted or
// imported configurations repair to the all-eligible default.
#pragma once
#include "ScreensaverRenderer.h"

#include <QRandomGenerator>

namespace kaeru {

class ColorShiftRenderer final : public ScreensaverRenderer {
public:
    ColorShiftRenderer();

    QString id() const override { return QStringLiteral("color-shift"); }
    QString displayName() const override { return QStringLiteral("Color Shift"); }
    QString description() const override
    {
        return QStringLiteral("Cycles through solid colours. Colours you exclude are never shown.");
    }

    QList<SettingSpec> settingsSchema() const override;
    QVariantMap validateConfig(const QVariantMap& config) const override;

    void start(const QVariantMap& config, qint64 startEpochMs,
               const QString& assetDir = QString()) override;
    void stop() override;
    void render(QPainter& painter, const QRectF& target, qint64 elapsedMs) const override;
    bool animated() const override { return true; }

    // Fixed in-code colour catalogue (id, label, value).
    static QList<ColorSpec> catalogue();
    // Eligible colour ids for a (validated) config. Empty exclusions => all.
    static QStringList eligibleColorIds(const QVariantMap& validatedConfig);
    // Test hook: fix the random sequence seed. Call before start().
    void setSeed(quint64 seed) { m_seed = seed; m_hasSeed = true; }

private:
    QString colorAtStep(qint64 step) const;  // deterministic sequence lookup
    void ensureSequence(qint64 upToStep) const;

    mutable QVariantMap m_config;
    mutable QList<ColorSpec> m_eligible;
    mutable QList<QString> m_sequence;  // random-mode colour ids, no repeats
    quint64 m_seed = 0;
    bool m_hasSeed = false;
    mutable quint64 m_runSeed = 0;  // captured once per start() call
};

} // namespace kaeru
