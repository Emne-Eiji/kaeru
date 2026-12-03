// Kaeru — per-user autostart interface (spec §7)
// Opt-in only. An adapter edits Kaeru's own user entry and nothing else; it
// must never require elevation or enable a system-wide mechanism.
#pragma once
#include <QObject>
#include <QString>

namespace kaeru {

class AutostartBackend : public QObject {
    Q_OBJECT
public:
    enum class State : quint8 {
        Unavailable,
        Disabled,
        Enabled,
        StaleEntry,      // entry exists but points at another install/path
        DisabledBySystem // OS-level startup switch is off (Windows)
    };
    Q_ENUM(State)

    explicit AutostartBackend(QObject* parent = nullptr)
        : QObject(parent)
    {
    }
    ~AutostartBackend() override = default;

    virtual bool isEnabled() const = 0;
    virtual bool enable(const QString& extraArgs = QString()) = 0; // default: --background
    virtual bool disable() = 0;

    // Diagnostics: where the entry lives and the last failure, if any.
    virtual QString entryPath() const = 0;
    virtual QString lastError() const = 0;

    // Richer status for the Settings page (Windows startup approval etc.).
    virtual State state() const
    {
        return isEnabled() ? State::Enabled : State::Disabled;
    }
    virtual QString statusDetail() const { return QString(); }

    // Clears an OS-level disable and rewrites the entry with the same
    // arguments. Safe no-op elsewhere.
    virtual bool repair(const QString& extraArgs = QStringLiteral("--background"))
    {
        return enable(extraArgs);
    }
};

} // namespace kaeru
