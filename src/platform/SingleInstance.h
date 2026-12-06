// Kaeru — single-instance lock + local control transport (spec §7, ADR-005)
// Linux owns the D-Bus name io.github.kaeru.Kaeru; Windows uses a named mutex
// plus QLocalServer. A second launch forwards commands or activates the
// running instance, then exits.
#pragma once
#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QThread>
#include <QVariantMap>

#include <functional>
#include <utility>

namespace kaeru {

struct ControlReply {
    bool ok = false;
    int exitCode = 0; // 0 ok · 2 usage · 3 not running · 4 failed · 5 denied
    QString output;
};

class SingleInstance : public QObject {
    Q_OBJECT
public:
    using CommandHandler = std::function<ControlReply(
        const QString& command, const QStringList& operands, const QVariantMap& options)>;

    explicit SingleInstance(QObject* parent = nullptr)
        : QObject(parent)
    {
    }
    ~SingleInstance() override = default;

    // Tries to become the primary instance. Returns false when another
    // instance already owns the lock.
    virtual bool tryAcquire() = 0;

    // Second-launch helper: asks the running instance to show its window.
    virtual bool activateExisting() = 0;

    // Version reported by the running instance. Empty means the running
    // instance could not report a version (for example an older build).
    virtual QString runningVersion() { return QString(); }

    // True when the last runningVersion() query used a compatibility fallback
    // because the running instance predates the explicit version handshake.
    // A same-version legacy instance must still be replaced after an in-place
    // upgrade; otherwise the new binary exits and the old build keeps serving.
    virtual bool runningVersionIsLegacy() const { return false; }

    // Asks the running instance to quit gracefully. Returns false when the
    // request could not be delivered.
    virtual bool requestQuit() { return false; }

    // If a different Kaeru version owns the instance lock, ask it to quit,
    // wait for the lock, and become the primary instance. Returns true when
    // this process took over; false when no takeover was needed or possible.
    bool takeOverIfOutdated(const QString& currentVersion, int timeoutMs = 5000)
    {
        const QString running = runningVersion();
        if (running.isEmpty())
            return false;
        if (running == currentVersion && !runningVersionIsLegacy())
            return false;
        requestQuit();
        QElapsedTimer timer;
        timer.start();
        while (timer.elapsed() < timeoutMs) {
            if (tryAcquire())
                return true;
            QThread::msleep(100);
        }
        return false;
    }

    // Console-command transport. Returns false when no instance is reachable
    // or the platform has no local control channel.
    virtual bool sendCommand(const QString& command, const QStringList& operands,
                             const QVariantMap& options, ControlReply* reply,
                             int timeoutMs = 5000)
    {
        Q_UNUSED(command)
        Q_UNUSED(operands)
        Q_UNUSED(options)
        Q_UNUSED(reply)
        Q_UNUSED(timeoutMs)
        return false;
    }

    void setCommandHandler(CommandHandler handler) { m_handler = std::move(handler); }

signals:
    void activationRequested();

protected:
    CommandHandler m_handler;
};

} // namespace kaeru
