#include "WindowsPowerMonitor.h"
#include "WindowsUtil.h"

#include <QDebug>

namespace kaeru {

namespace {
const wchar_t* kWindowClass = L"KaeruPowerMonitorWindow";
}

WindowsPowerMonitor::WindowsPowerMonitor(QObject* parent)
    : PowerMonitor(parent)
{
    WNDCLASSEXW wc {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &WindowsPowerMonitor::wndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = kWindowClass;
    RegisterClassExW(&wc); // harmless if it already exists

    m_hwnd = CreateWindowExW(0, kWindowClass, L"Kaeru power monitor", WS_POPUP,
                             0, 0, 0, 0, nullptr, nullptr, wc.hInstance, this);
    if (!m_hwnd) {
        m_detail = QStringLiteral("cannot create power-event window: %1").arg(win::lastError());
        qWarning() << "[kaeru] power monitor:" << m_detail;
        return;
    }

    // Required for reliable PBT_APMSUSPEND on Modern Standby systems.
    m_notify = RegisterSuspendResumeNotification(m_hwnd, DEVICE_NOTIFY_WINDOW_HANDLE);
    if (!m_notify) {
        m_detail = QStringLiteral("suspend/resume registration failed: %1").arg(win::lastError());
        qWarning() << "[kaeru] power monitor:" << m_detail;
    } else {
        m_detail = QStringLiteral("WM_POWERBROADCAST + RegisterSuspendResumeNotification");
    }
}

WindowsPowerMonitor::~WindowsPowerMonitor()
{
    if (m_notify)
        UnregisterSuspendResumeNotification(m_notify);
    if (m_hwnd)
        DestroyWindow(m_hwnd);
    UnregisterClassW(kWindowClass, GetModuleHandleW(nullptr));
}

LRESULT CALLBACK WindowsPowerMonitor::wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (msg == WM_NCCREATE) {
        auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
        auto* self = static_cast<WindowsPowerMonitor*>(create->lpCreateParams);
        // m_hwnd is assigned only after CreateWindowExW returns; messages sent
        // during creation still need a valid handle for DefWindowProcW.
        self->m_hwnd = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    auto* self = reinterpret_cast<WindowsPowerMonitor*>(
        GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (self)
        return self->handleMessage(msg, wParam, lParam);
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT WindowsPowerMonitor::handleMessage(UINT msg, WPARAM wParam, LPARAM lParam)
{
    Q_UNUSED(lParam)
    if (msg != WM_POWERBROADCAST)
        return DefWindowProcW(m_hwnd, msg, wParam, lParam);

    switch (wParam) {
    case PBT_APMSUSPEND:
        if (!m_preparing) {
            m_preparing = true;
            emit prepareForSleep(true);
        }
        break;
    case PBT_APMRESUMEAUTOMATIC:
    case PBT_APMRESUMESUSPEND: {
        // Both messages can arrive for one resume; emit exactly one boundary
        // (the first resume event after the suspend).
        if (!m_preparing)
            break;
        m_preparing = false;
        emit prepareForSleep(false);
        break;
    }
    case PBT_APMPOWERSTATUSCHANGE:
        break;
    default:
        break;
    }
    return TRUE;
}

} // namespace kaeru
