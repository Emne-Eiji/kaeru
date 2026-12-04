// Kaeru — Windows inhibition backend using documented power requests.
// PowerCreateRequest/PowerSetRequest give a per-binding handle with a reason
// string that appears in `powercfg /requests`, matching Kaeru's honest
// "requested != effective" model. Display-on always also holds a system
// request because Windows has no display-only request that survives sleep.
#pragma once
#include "core/InhibitionBackend.h"

#include <QHash>
#include <QString>

#include <windows.h>

namespace kaeru {

class WindowsInhibitBackend final : public InhibitionBackend {
    Q_OBJECT
public:
    explicit WindowsInhibitBackend(QObject* parent = nullptr);
    ~WindowsInhibitBackend() override;

    QString backendId() const override { return QStringLiteral("windows-power-request"); }
    Capabilities supportedCapabilities() const override
    {
        return Capability::SystemSleep | Capability::SessionIdle;
    }
    QString availabilityDetail() const override;

    QString acquire(Capabilities capabilities, const QString& reason) override;
    void release(const QString& bindingId) override;
    bool serviceReachable() const override { return true; }
    void onResume() override;

private:
    struct Binding {
        QString id;
        Capabilities capabilities;
        // PowerCreateRequest keeps this pointer for the lifetime of the
        // handle. QString shares its UTF-16 buffer across copies, so the
        // pointer stays valid after the binding moves into m_bindings.
        QString reason;
        HANDLE handle = nullptr;
        bool wantsDisplay = false;
        bool active = false;
        bool stale = false;
    };

    bool createHandle(Binding& binding, QString* error);
    void clearHandle(Binding& binding);

    QHash<QString, Binding> m_bindings;
    quint64 m_sequence = 0;
};

} // namespace kaeru
