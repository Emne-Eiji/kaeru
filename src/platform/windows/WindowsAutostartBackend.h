// Kaeru — Windows autostart via the per-user Run key (spec §6.7).
// HKCU only: no admin, no service, no scheduled task, no second mechanism.
// Reads Windows' own StartupApproved switch so Settings never claims an
// autostart that Task Manager has disabled.
#pragma once
#include "platform/AutostartBackend.h"

#include <QString>

namespace kaeru {

class WindowsAutostartBackend final : public AutostartBackend {
    Q_OBJECT
public:
    explicit WindowsAutostartBackend(QObject* parent = nullptr);

    bool isEnabled() const override;
    bool enable(const QString& extraArgs = QString()) override;
    bool disable() override;

    QString entryPath() const override;
    QString lastError() const override { return m_lastError; }

    State state() const override;
    QString statusDetail() const override;
    bool repair(const QString& extraArgs = QStringLiteral("--background")) override;

private:
    QString commandLine(const QString& extraArgs) const;
    bool readRunValue(QString* value) const;
    bool runValueMatches(const QString& value) const;
    bool startupApprovedDisabled() const;
    void clearStartupApproved();

    mutable QString m_lastError;
};

} // namespace kaeru
