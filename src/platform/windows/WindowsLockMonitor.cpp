#include "WindowsLockMonitor.h"
#include "WindowsUtil.h"

#include <QDebug>

#include <wtsapi32.h>

namespace kaeru {

namespace {
const wchar_t* kWindowClass = L"KaeruSessionLockWindow";
}

WindowsLockMonitor::WindowsLockMonitor(QObject* parent)
    : LockMonitor(parent)
{
    WNDCLASSEXW wc {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &WindowsLockMonitor::wndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = kWindowClass;
    RegisterClassExW(&wc);

    m_hwnd = CreateWindowExW(0, kWindowClass, L"Kaeru session lock monitor", WS_POPUP,
                             0, 0, 0, 0, nullptr, nullptr, wc.hInstance, this);
    if (!m_hwnd) {
        qWarning() << "[kaeru] lock monitor: cannot create window:"
                   << win::lastError();
        return;
    }
    m_registered = WTSRegisterSessionNotification(m_hwnd, NOTIFY_FOR_THIS_SESSION);
    if (!m_registered)
        qWarning() << "[kaeru] lock monitor: WTSRegisterSessionNotification failed:"
                   << win::lastError();
}

WindowsLockMonitor::~WindowsLockMonitor()
{
    if (m_hwnd && m_registered)
        WTSUnRegisterSessionNotification(m_hwnd);
    if (m_hwnd)
        DestroyWindow(m_hwnd);
    UnregisterClassW(kWindowClass, GetModuleHandleW(nullptr));
}

LRESULT CALLBACK WindowsLockMonitor::wndProc(HWND hwnd, UINT msg, WPARAM wParam,
                                             LPARAM lParam)
{
    if (msg == WM_NCCREATE) {
        auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
        auto* self = static_cast<WindowsLockMonitor*>(create->lpCreateParams);
        // m_hwnd is assigned only after CreateWindowExW returns; messages sent
        // during creation still need a valid handle for DefWindowProcW.
        self->m_hwnd = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    auto* self = reinterpret_cast<WindowsLockMonitor*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (self)
        return self->handleMessage(msg, wParam, lParam);
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT WindowsLockMonitor::handleMessage(UINT msg, WPARAM wParam, LPARAM lParam)
{
    Q_UNUSED(lParam)
    if (msg == WM_WTSSESSION_CHANGE) {
        if (wParam == WTS_SESSION_LOCK && !m_locked) {
            m_locked = true;
            emit lockStateChanged(true);
        } else if (wParam == WTS_SESSION_UNLOCK && m_locked) {
            m_locked = false;
            emit lockStateChanged(false);
        }
        return 0;
    }
    return DefWindowProcW(m_hwnd, msg, wParam, lParam);
}

} // namespace kaeru
