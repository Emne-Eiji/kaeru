#include "WindowsInhibitBackend.h"
#include "WindowsUtil.h"

#include <QMetaObject>

namespace kaeru {

WindowsInhibitBackend::WindowsInhibitBackend(QObject* parent)
    : InhibitionBackend(parent)
{
}

WindowsInhibitBackend::~WindowsInhibitBackend()
{
    for (auto it = m_bindings.begin(); it != m_bindings.end(); ++it)
        clearHandle(it.value());
    m_bindings.clear();
}

QString WindowsInhibitBackend::availabilityDetail() const
{
    return QStringLiteral(
        "Windows power requests (PowerCreateRequest). Verify with "
        "`powercfg /requests` in an elevated prompt. Windows may end the "
        "request during Modern Standby on battery, and always ends it on "
        "user-initiated sleep.");
}

bool WindowsInhibitBackend::createHandle(Binding& binding, QString* error)
{
    REASON_CONTEXT context {};
    context.Version = POWER_REQUEST_CONTEXT_VERSION;
    context.Flags = POWER_REQUEST_CONTEXT_SIMPLE_STRING;
    context.Reason.SimpleReasonString =
        const_cast<LPWSTR>(reinterpret_cast<LPCWSTR>(binding.reason.utf16()));

    HANDLE handle = PowerCreateRequest(&context);
    if (handle == INVALID_HANDLE_VALUE) {
        *error = QStringLiteral("PowerCreateRequest failed: %1").arg(win::lastError());
        return false;
    }

    // System sleep is always requested: Windows documents that a display
    // request must be paired with it, and a display-only guarantee does not
    // exist through the sleep timeout.
    if (!PowerSetRequest(handle, PowerRequestSystemRequired)) {
        *error = QStringLiteral("PowerSetRequest(SystemRequired) failed: %1")
                     .arg(win::lastError());
        CloseHandle(handle);
        return false;
    }

    if (binding.wantsDisplay
        && !PowerSetRequest(handle, PowerRequestDisplayRequired)) {
        const QString detail = QStringLiteral("PowerSetRequest(DisplayRequired) failed: %1")
                                   .arg(win::lastError());
        PowerClearRequest(handle, PowerRequestSystemRequired);
        CloseHandle(handle);
        *error = detail;
        return false;
    }

    binding.handle = handle;
    binding.active = true;
    binding.stale = false;
    return true;
}

void WindowsInhibitBackend::clearHandle(Binding& binding)
{
    if (binding.handle && binding.handle != INVALID_HANDLE_VALUE) {
        // Clearing a request type that was never set is harmless; ignore the
        // result so release stays idempotent even after a suspend reset.
        PowerClearRequest(binding.handle, PowerRequestDisplayRequired);
        PowerClearRequest(binding.handle, PowerRequestSystemRequired);
        CloseHandle(binding.handle);
    }
    binding.handle = nullptr;
    binding.active = false;
    binding.stale = false;
}

QString WindowsInhibitBackend::acquire(Capabilities capabilities, const QString& reason)
{
    Binding binding;
    binding.id = QStringLiteral("win-power-%1").arg(++m_sequence);
    binding.capabilities = capabilities;
    binding.wantsDisplay = capabilities.testFlag(Capability::SessionIdle);

    binding.reason = reason.trimmed().isEmpty()
        ? QStringLiteral("Kaeru keep awake")
        : QStringLiteral("Kaeru: %1").arg(reason.trimmed());

    QString error;
    if (!createHandle(binding, &error)) {
        // Emit asynchronously: the coordinator inserts the binding after
        // acquire() returns and would otherwise drop a synchronous failure.
        const QString id = binding.id;
        QMetaObject::invokeMethod(this, [this, id, error] {
            emit bindingFailed(id, false, error);
        }, Qt::QueuedConnection);
        return binding.id;
    }

    m_bindings.insert(binding.id, binding);
    const QString id = binding.id;
    QMetaObject::invokeMethod(this, [this, id] {
        emit bindingActivated(id);
    }, Qt::QueuedConnection);
    return id;
}

void WindowsInhibitBackend::release(const QString& bindingId)
{
    auto it = m_bindings.find(bindingId);
    if (it == m_bindings.end())
        return;
    clearHandle(it.value());
    m_bindings.erase(it);
}

void WindowsInhibitBackend::onResume()
{
    // Windows terminates power requests across suspend. Recreate each logical
    // binding with the same id so the coordinator does not need to re-resolve.
    QStringList lost;
    for (auto it = m_bindings.begin(); it != m_bindings.end(); ++it) {
        Binding& binding = it.value();
        if (!binding.active && !binding.stale)
            continue;
        clearHandle(binding);
        QString error;
        if (!createHandle(binding, &error)) {
            lost << binding.id + QStringLiteral("|") + error;
        }
    }
    for (const QString& entry : lost) {
        const int split = entry.indexOf(QLatin1Char('|'));
        const QString id = entry.left(split);
        const QString reason = entry.mid(split + 1);
        QMetaObject::invokeMethod(this, [this, id, reason] {
            emit bindingLost(id, reason);
        }, Qt::QueuedConnection);
    }
}

} // namespace kaeru
