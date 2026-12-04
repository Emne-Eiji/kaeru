// Kaeru — single-instance lock + local control transport (spec §7, ADR-005)
// Linux owns the D-Bus name io.github.kaeru.Kaeru; Windows uses a named mutex
// plus QLocalServer. A second launch forwards commands or activates the
// running instance, then exits.
#pragma once
#include <QObject>
#include <QString>
#include <QStringList>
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
