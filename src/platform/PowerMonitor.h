// Kaeru — platform-neutral suspend/resume monitor (spec §6.6, ADR-003)
// Implementations report the suspend boundary honestly: available() is only
// true when the OS actually delivers the relevant signal.
#pragma once
#include <QObject>
#include <QString>

namespace kaeru {

class PowerMonitor : public QObject {
    Q_OBJECT
public:
    explicit PowerMonitor(QObject* parent = nullptr)
        : QObject(parent)
    {
    }
    ~PowerMonitor() override = default;

    virtual bool available() const = 0;
    virtual bool preparingForSleep() const = 0;
    virtual QString sourceName() const { return QString(); }
    // Diagnostic status: available | unavailable | degraded. Adapters that
    // have only a partial signal path should report degraded rather than
    // claiming full support.
    virtual QString availabilityStatus() const
    {
        return available() ? QStringLiteral("available") : QStringLiteral("unavailable");
    }
    // Additional platform-specific status for diagnostics. Empty means the
    // adapter has no extra detail to report.
    virtual QString detail() const { return QString(); }

signals:
    // start=true: system is about to suspend; start=false: resumed.
    void prepareForSleep(bool start);
};

} // namespace kaeru
