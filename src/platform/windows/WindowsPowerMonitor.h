// Kaeru — Windows suspend/resume monitor (modern standby aware).
// A hidden top-level window (not HWND_MESSAGE: broadcast power messages are
// not delivered to message-only windows) receives WM_POWERBROADCAST.
#pragma once
#include "platform/PowerMonitor.h"

#include <QString>

#include <windows.h>

namespace kaeru {

class WindowsPowerMonitor final : public PowerMonitor {
    Q_OBJECT
public:
    explicit WindowsPowerMonitor(QObject* parent = nullptr);
    ~WindowsPowerMonitor() override;

    bool available() const override { return m_hwnd != nullptr; }
    bool preparingForSleep() const override { return m_preparing; }
    QString sourceName() const override
    {
        return QStringLiteral("Windows power broadcast (WM_POWERBROADCAST)");
    }
    QString availabilityStatus() const override
    {
        if (!m_hwnd)
            return QStringLiteral("unavailable");
        return m_notify ? QStringLiteral("available") : QStringLiteral("degraded");
    }
    QString detail() const override { return m_detail; }

private:
    static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT handleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    HWND m_hwnd = nullptr;
    HPOWERNOTIFY m_notify = nullptr;
    bool m_preparing = false;
    QString m_detail;
};

} // namespace kaeru
