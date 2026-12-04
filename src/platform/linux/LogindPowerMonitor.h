// Kaeru — logind power monitor: PrepareForSleep signal + CanSuspend state
// (spec §6.6: suspend boundary handling; also feeds diagnostics evidence)
#pragma once
#include "platform/PowerMonitor.h"

namespace kaeru {

class LogindPowerMonitor final : public PowerMonitor {
    Q_OBJECT
public:
    explicit LogindPowerMonitor(QObject* parent = nullptr);
    bool available() const override { return m_available; }
    bool preparingForSleep() const override { return m_preparing; }
    QString sourceName() const override { return QStringLiteral("logind"); }

private slots:
    void onPrepareForSleepSignal(bool start) { m_preparing = start; emit prepareForSleep(start); }

private:
    bool m_available = false;
    bool m_preparing = false;
};

} // namespace kaeru
