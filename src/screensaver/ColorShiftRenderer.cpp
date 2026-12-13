#include "ColorShiftRenderer.h"

#include <QColor>

namespace kaeru {

namespace {

constexpr qint64 kDefaultHoldSeconds = 5;
constexpr qint64 kMinHoldSeconds = 1;
constexpr qint64 kMaxHoldSeconds = 60;
constexpr qint64 kDefaultTransitionMs = 1000;
constexpr qint64 kMaxTransitionMs = 5000;

qint64 clampedMs(const QVariant& value, qint64 defltMs, qint64 minMs, qint64 maxMs)
{
    bool ok = false;
    const double seconds = value.toDouble(&ok);
    if (!ok || seconds <= 0.0)
        return defltMs;
    const qint64 ms = qRound64(seconds * 1000.0);
    return qBound(minMs, ms, maxMs);
}

QColor blend(const QColor& a, const QColor& b, double t)
{
    t = qBound(0.0, t, 1.0);
    return QColor(qRound(a.red() + (b.red() - a.red()) * t),
                  qRound(a.green() + (b.green() - a.green()) * t),
                  qRound(a.blue() + (b.blue() - a.blue()) * t));
}

const QColor* findColor(const QList<ColorSpec>& catalogue, const QString& id)
{
    for (const ColorSpec& spec : catalogue) {
        if (spec.id == id)
            return &spec.color;
    }
    return nullptr;
}

} // namespace

ColorShiftRenderer::ColorShiftRenderer() = default;

QList<ColorSpec> ColorShiftRenderer::catalogue()
{
    return {
        { QStringLiteral("red"), QStringLiteral("Red"), QColor(0xd9, 0x2b, 0x2b) },
        { QStringLiteral("orange"), QStringLiteral("Orange"), QColor(0xe8, 0x7c, 0x1e) },
        { QStringLiteral("yellow"), QStringLiteral("Yellow"), QColor(0xe8, 0xc8, 0x1e) },
        { QStringLiteral("green"), QStringLiteral("Green"), QColor(0x2e, 0x9e, 0x44) },
        { QStringLiteral("teal"), QStringLiteral("Teal"), QColor(0x14, 0xa3, 0x8c) },
        { QStringLiteral("blue"), QStringLiteral("Blue"), QColor(0x2b, 0x5c, 0xd9) },
        { QStringLiteral("violet"), QStringLiteral("Violet"), QColor(0x7b, 0x3f, 0xc9) },
        { QStringLiteral("pink"), QStringLiteral("Pink"), QColor(0xe8, 0x6b, 0xa8) },
        { QStringLiteral("brown"), QStringLiteral("Brown"), QColor(0x8a, 0x5a, 0x2b) },
        { QStringLiteral("gray"), QStringLiteral("Gray"), QColor(0x8c, 0x8f, 0x94) },
        { QStringLiteral("white"), QStringLiteral("White"), QColor(0xf2, 0xf2, 0xf2) },
        { QStringLiteral("black"), QStringLiteral("Black"), QColor(0x12, 0x12, 0x12) },
    };
}

QList<SettingSpec> ColorShiftRenderer::settingsSchema() const
{
    SettingSpec excluded;
    excluded.key = QStringLiteral("excludedColors");
    excluded.label = QStringLiteral("Excluded colours");
    excluded.type = SettingSpec::Type::ColorExclusionList;
    excluded.deflt = QStringList{};
    excluded.colors = catalogue();

    SettingSpec hold;
    hold.key = QStringLiteral("holdSeconds");
    hold.label = QStringLiteral("Time each colour is shown (seconds)");
    hold.type = SettingSpec::Type::Double;
    hold.minValue = double(kMinHoldSeconds);
    hold.maxValue = double(kMaxHoldSeconds);
    hold.step = 0.5;
    hold.deflt = double(kDefaultHoldSeconds);

    SettingSpec transition;
    transition.key = QStringLiteral("transition");
    transition.label = QStringLiteral("Transition animation");
    transition.type = SettingSpec::Type::Choice;
    transition.deflt = QStringLiteral("crossfade");
    transition.options = {
        { QStringLiteral("crossfade"), QStringLiteral("Crossfade") },
        { QStringLiteral("fade-through-black"), QStringLiteral("Fade through black") },
        { QStringLiteral("cut"), QStringLiteral("Cut (no transition)") },
    };

    SettingSpec transitionSeconds;
    transitionSeconds.key = QStringLiteral("transitionSeconds");
    transitionSeconds.label = QStringLiteral("Transition duration (seconds)");
    transitionSeconds.type = SettingSpec::Type::Double;
    transitionSeconds.minValue = 0.0;
    transitionSeconds.maxValue = double(kMaxTransitionMs) / 1000.0;
    transitionSeconds.step = 0.25;
    transitionSeconds.deflt = double(kDefaultTransitionMs) / 1000.0;

    SettingSpec mode;
    mode.key = QStringLiteral("selectionMode");
    mode.label = QStringLiteral("Colour order");
    mode.type = SettingSpec::Type::Choice;
    mode.deflt = QStringLiteral("random");
    mode.options = {
        { QStringLiteral("random"), QStringLiteral("Random") },
        { QStringLiteral("sequential"), QStringLiteral("Sequential") },
    };

    return { excluded, hold, transition, transitionSeconds, mode };
}

QVariantMap ColorShiftRenderer::validateConfig(const QVariantMap& config) const
{
    QVariantMap out;

    const QList<ColorSpec> cat = catalogue();
    QStringList known;
    known.reserve(cat.size());
    for (const ColorSpec& spec : cat)
        known.append(spec.id);

    QStringList excluded;
    const QStringList wanted = config.value(QStringLiteral("excludedColors")).toStringList();
    for (const QString& id : wanted) {
        if (known.contains(id) && !excluded.contains(id))
            excluded.append(id);
    }
    // All-excluded repairs to all-eligible (never an empty palette).
    if (excluded.size() >= known.size())
        excluded.clear();
    out.insert(QStringLiteral("excludedColors"), excluded);

    out.insert(QStringLiteral("holdSeconds"),
               double(clampedMs(config.value(QStringLiteral("holdSeconds")),
                                kDefaultHoldSeconds * 1000,
                                kMinHoldSeconds * 1000,
                                kMaxHoldSeconds * 1000)) / 1000.0);

    const QString transition = config.value(QStringLiteral("transition"),
                                            QStringLiteral("crossfade")).toString();
    out.insert(QStringLiteral("transition"),
               (transition == QLatin1String("fade-through-black") ||
                transition == QLatin1String("cut"))
                   ? transition
                   : QStringLiteral("crossfade"));

    out.insert(QStringLiteral("transitionSeconds"),
               double(clampedMs(config.value(QStringLiteral("transitionSeconds")),
                                kDefaultTransitionMs, 0, kMaxTransitionMs)) / 1000.0);

    const QString mode = config.value(QStringLiteral("selectionMode"),
                                      QStringLiteral("random")).toString();
    out.insert(QStringLiteral("selectionMode"),
               mode == QLatin1String("sequential") ? mode : QStringLiteral("random"));
    return out;
}

QStringList ColorShiftRenderer::eligibleColorIds(const QVariantMap& validatedConfig)
{
    const QStringList excluded =
        validatedConfig.value(QStringLiteral("excludedColors")).toStringList();
    QStringList eligible;
    for (const ColorSpec& spec : catalogue()) {
        if (!excluded.contains(spec.id))
            eligible.append(spec.id);
    }
    if (eligible.isEmpty()) {  // defensive; validateConfig already repairs
        for (const ColorSpec& spec : catalogue())
            eligible.append(spec.id);
    }
    return eligible;
}

void ColorShiftRenderer::start(const QVariantMap& config, qint64 startEpochMs,
                               const QString& assetDir)
{
    Q_UNUSED(startEpochMs)
    Q_UNUSED(assetDir)
    m_config = validateConfig(config);
    m_eligible.clear();
    const QList<ColorSpec> cat = catalogue();
    for (const QString& id : eligibleColorIds(m_config)) {
        if (const QColor* c = findColor(cat, id))
            m_eligible.append({ id, QString(), *c });
    }
    m_sequence.clear();
    m_runSeed = m_hasSeed ? m_seed : QRandomGenerator::global()->generate64();
}

void ColorShiftRenderer::stop()
{
    m_sequence.clear();
    m_eligible.clear();
    m_config.clear();
}

void ColorShiftRenderer::ensureSequence(qint64 upToStep) const
{
    if (m_sequence.size() > upToStep || m_eligible.isEmpty())
        return;
    QRandomGenerator rng(m_runSeed);
    // Rebuild deterministically from the per-run seed (test reproducibility
    // independent of how many frames were rendered before).
    QStringList seq;
    QString previous;
    const qint64 wanted = upToStep + 16;
    const int n = m_eligible.size();
    while (seq.size() < wanted) {
        int idx = rng.bounded(n);
        if (n > 1 && m_eligible[idx].id == previous)
            idx = (idx + 1) % n;
        previous = m_eligible[idx].id;
        seq.append(previous);
    }
    m_sequence = seq;
}

QString ColorShiftRenderer::colorAtStep(qint64 step) const
{
    if (m_eligible.isEmpty())
        return QStringLiteral("black");
    if (m_config.value(QStringLiteral("selectionMode")) == QLatin1String("sequential")) {
        const qint64 n = m_eligible.size();
        return m_eligible.at(int(step % n)).id;
    }
    ensureSequence(step);
    if (step < m_sequence.size())
        return m_sequence.at(int(step));
    return m_sequence.last();
}

void ColorShiftRenderer::render(QPainter& painter, const QRectF& target, qint64 elapsedMs) const
{
    if (m_eligible.isEmpty()) {
        painter.fillRect(target, QColor(0x12, 0x12, 0x12));
        return;
    }
    const qint64 holdMs = qRound64(m_config.value(QStringLiteral("holdSeconds"), 5.0).toDouble() * 1000.0);
    const QString transition = m_config.value(QStringLiteral("transition"),
                                              QStringLiteral("crossfade")).toString();
    qint64 transitionMs = qRound64(
        m_config.value(QStringLiteral("transitionSeconds"), 1.0).toDouble() * 1000.0);
    if (transition == QLatin1String("cut"))
        transitionMs = 0;
    const qint64 cycleMs = qMax<qint64>(holdMs, 1) + qMax<qint64>(transitionMs, 0);

    const qint64 step = elapsedMs / cycleMs;
    const qint64 within = elapsedMs % cycleMs;

    const QList<ColorSpec> cat = catalogue();
    const QColor* currentPtr = findColor(cat, colorAtStep(step));
    const QColor current = currentPtr ? *currentPtr : QColor(0x12, 0x12, 0x12);

    QColor shown = current;
    if (transitionMs > 0 && within >= holdMs) {
        const double u = double(within - holdMs) / double(transitionMs);
        const QColor* nextPtr = findColor(cat, colorAtStep(step + 1));
        const QColor next = nextPtr ? *nextPtr : current;
        if (transition == QLatin1String("fade-through-black")) {
            const QColor black(0x00, 0x00, 0x00);
            shown = (u < 0.5) ? blend(current, black, u * 2.0)
                              : blend(black, next, (u - 0.5) * 2.0);
        } else {
            shown = blend(current, next, u);
        }
    }
    painter.fillRect(target, shown);
}

} // namespace kaeru
