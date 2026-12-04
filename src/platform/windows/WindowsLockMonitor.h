// Kaeru — Windows session lock monitor (WTS). Observes only; never unlocks.
#pragma once
#include "platform/LockMonitor.h"

#include <QString>

#include <windows.h>

namespace kaeru {

class WindowsLockMonitor final : public LockMonitor {
    Q_OBJECT
public:
    explicit WindowsLockMonitor(QObject* parent = nullptr);
    ~WindowsLockMonitor() override;

    bool available() const override { return m_hwnd != nullptr && m_registered; }
    QString sourceName() const override
    {
        return m_registered ? QStringLiteral("Windows Terminal Services (WTS)")
                            : QString();
    }
    bool isLocked() const override { return m_locked; }

private:
    static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT handleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    HWND m_hwnd = nullptr;
    bool m_registered = false;
    bool m_locked = false;
};

} // namespace kaeru
