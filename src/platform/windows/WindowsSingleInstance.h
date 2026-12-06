// Kaeru — Windows single instance + local control transport.
// A per-session named mutex is the instance lock; a QLocalServer named pipe
// carries control commands as one-line JSON. Both are per-user: no TCP port,
// no machine-wide pipe, no admin.
#pragma once
#include "platform/SingleInstance.h"

#include <QByteArray>
#include <QString>

#include <windows.h>

class QLocalServer;
class QLocalSocket;

namespace kaeru {

class WindowsSingleInstance final : public SingleInstance {
    Q_OBJECT
public:
    explicit WindowsSingleInstance(QObject* parent = nullptr);
    ~WindowsSingleInstance() override;

    bool tryAcquire() override;
    bool activateExisting() override;
    QString runningVersion() override;
    bool runningVersionIsLegacy() const override;
    bool requestQuit() override;
    bool sendCommand(const QString& command, const QStringList& operands,
                     const QVariantMap& options, ControlReply* reply,
                     int timeoutMs = 5000) override;

private:
    void onNewConnection();
    void readFromSocket(QLocalSocket* socket);
    void handleLine(QLocalSocket* socket, const QByteArray& line);
    static QString pipeName();

    HANDLE m_mutex = nullptr;
    QLocalServer* m_server = nullptr;
    bool m_primary = false;
    bool m_legacyVersionProtocol = false;
};

} // namespace kaeru
