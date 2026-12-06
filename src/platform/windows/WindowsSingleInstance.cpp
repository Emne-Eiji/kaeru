#include "WindowsSingleInstance.h"
#include "WindowsUtil.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QThread>
#include <QVariantMap>

namespace kaeru {

namespace {
const wchar_t* kMutexName = L"Local\\Kaeru.SingleInstance";
const char* kBufferProperty = "kaeruControlBuffer";
constexpr int kMaxRequestBytes = 64 * 1024; // fixed command set, tiny payloads
} // namespace

WindowsSingleInstance::WindowsSingleInstance(QObject* parent)
    : SingleInstance(parent)
{
}

WindowsSingleInstance::~WindowsSingleInstance()
{
    if (m_server) {
        m_server->close();
        QLocalServer::removeServer(pipeName());
    }
    if (m_mutex) {
        ReleaseMutex(m_mutex);
        CloseHandle(m_mutex);
    }
}

QString WindowsSingleInstance::pipeName()
{
    // Local\\ named objects are already scoped to the logon session; include
    // the user name so a manually-created global pipe cannot be mistaken for
    // Kaeru's own endpoint.
    QString user = qEnvironmentVariable("USERNAME");
    if (user.isEmpty())
        user = QStringLiteral("user");
    for (QChar& c : user) {
        if (!c.isLetterOrNumber() && c != QLatin1Char('-') && c != QLatin1Char('_'))
            c = QLatin1Char('_');
    }
    return QStringLiteral("kaeru-control-%1").arg(user);
}

bool WindowsSingleInstance::tryAcquire()
{
    m_mutex = CreateMutexW(nullptr, TRUE, kMutexName);
    if (!m_mutex) {
        qWarning() << "[kaeru] cannot create the single-instance mutex:"
                   << win::lastError();
        return false;
    }
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(m_mutex);
        m_mutex = nullptr;
        m_primary = false;
        return false;
    }

    // A crash can leave the pipe name behind; the mutex already proved no
    // live instance, so removing the stale endpoint is safe.
    QLocalServer::removeServer(pipeName());
    m_server = new QLocalServer(this);
    m_server->setSocketOptions(QLocalServer::UserAccessOption);
    if (!m_server->listen(pipeName())) {
        qWarning() << "[kaeru] local control server could not listen:"
                   << m_server->errorString();
        // The mutex still guarantees one instance; the app remains usable even
        // if IPC is unavailable.
    } else {
        connect(m_server, &QLocalServer::newConnection, this,
                &WindowsSingleInstance::onNewConnection);
    }
    m_primary = true;
    return true;
}

bool WindowsSingleInstance::activateExisting()
{
    // A just-started instance may not have created the pipe yet. Retry for a
    // bounded ~2 seconds rather than starting a second tray icon.
    for (int attempt = 0; attempt < 3; ++attempt) {
        ControlReply reply;
        if (sendCommand(QStringLiteral("__activate__"), {}, {}, &reply, 700) && reply.ok)
            return true;
        if (attempt < 2)
            QThread::msleep(300);
    }
    return false;
}

QString WindowsSingleInstance::runningVersion()
{
    m_versionFallbackUsed = false;
    ControlReply reply;
    if (sendCommand(QStringLiteral("__version__"), {}, {}, &reply, 1000) && reply.ok)
        return reply.output.trimmed();

    // Older builds have no __version__ command; status --json carries it. The
    // fallback is also the build marker: two builds with the same version but
    // different control protocols are still different builds.
    m_versionFallbackUsed = true;
    QVariantMap options;
    options.insert(QStringLiteral("json"), true);
    ControlReply status;
    if (sendCommand(QStringLiteral("status"), { QStringLiteral("--json") },
                    options, &status, 1000)
        && status.ok) {
        const QJsonDocument document = QJsonDocument::fromJson(status.output.toUtf8());
        if (document.isObject())
            return document.object().value(QStringLiteral("version")).toString();
    }
    return QString();
}

bool WindowsSingleInstance::runningVersionIsLegacy() const
{
    return m_versionFallbackUsed;
}

bool WindowsSingleInstance::requestQuit()
{
    return sendCommand(QStringLiteral("quit"), {}, {}, nullptr, 1500);
}

void WindowsSingleInstance::onNewConnection()
{
    while (QLocalSocket* socket = m_server->nextPendingConnection()) {
        connect(socket, &QLocalSocket::readyRead, this,
                [this, socket] { readFromSocket(socket); });
        connect(socket, &QLocalSocket::disconnected, socket,
                &QObject::deleteLater);
        if (socket->bytesAvailable() > 0)
            readFromSocket(socket);
    }
}

void WindowsSingleInstance::readFromSocket(QLocalSocket* socket)
{
    QByteArray buffer = socket->property(kBufferProperty).toByteArray();
    buffer += socket->readAll();
    if (buffer.size() > kMaxRequestBytes) {
        // Refuse unbounded input; Kaeru's protocol never needs more.
        socket->write(QStringLiteral(
            "{\"ok\":false,\"exitCode\":2,\"output\":\"ERROR: request too large\"}\n")
                          .toUtf8());
        socket->flush();
        socket->disconnectFromServer();
        return;
    }
    int newline = buffer.indexOf('\n');
    while (newline >= 0) {
        const QByteArray line = buffer.left(newline).trimmed();
        buffer.remove(0, newline + 1);
        if (!line.isEmpty())
            handleLine(socket, line);
        newline = buffer.indexOf('\n');
    }
    socket->setProperty(kBufferProperty, buffer);
}

void WindowsSingleInstance::handleLine(QLocalSocket* socket, const QByteArray& line)
{
    const QJsonDocument document = QJsonDocument::fromJson(line);
    ControlReply reply;
    if (!document.isObject()) {
        reply.ok = false;
        reply.exitCode = 2;
        reply.output = QStringLiteral("ERROR: malformed control request");
    } else {
        const QJsonObject request = document.object();
        const QString command = request.value(QStringLiteral("command")).toString();
        QStringList operands;
        for (const QJsonValue& value : request.value(QStringLiteral("operands")).toArray())
            operands << value.toString();
        const QVariantMap options =
            request.value(QStringLiteral("options")).toObject().toVariantMap();

        if (command == QStringLiteral("__activate__")) {
            reply.ok = true;
            emit activationRequested();
        } else if (!m_handler) {
            reply.ok = false;
            reply.exitCode = 4;
            reply.output = QStringLiteral("ERROR: no command handler");
        } else {
            reply = m_handler(command, operands, options);
        }
    }

    QJsonObject response;
    response[QStringLiteral("ok")] = reply.ok;
    response[QStringLiteral("exitCode")] = reply.exitCode;
    response[QStringLiteral("output")] = reply.output;
    socket->write(QJsonDocument(response).toJson(QJsonDocument::Compact) + '\n');
    socket->flush();
    socket->disconnectFromServer();
}

bool WindowsSingleInstance::sendCommand(const QString& command,
                                        const QStringList& operands,
                                        const QVariantMap& options,
                                        ControlReply* reply, int timeoutMs)
{
    QLocalSocket socket;
    socket.connectToServer(pipeName());
    if (!socket.waitForConnected(qMin(timeoutMs, 1500)))
        return false;

    QJsonObject request;
    request[QStringLiteral("command")] = command;
    request[QStringLiteral("operands")] = QJsonArray::fromStringList(operands);
    request[QStringLiteral("options")] = QJsonObject::fromVariantMap(options);
    socket.write(QJsonDocument(request).toJson(QJsonDocument::Compact) + '\n');
    if (!socket.waitForBytesWritten(timeoutMs)) {
        socket.disconnectFromServer();
        return false;
    }

    QByteArray response = socket.readAll();
    while (!response.contains('\n') && socket.state() == QLocalSocket::ConnectedState
           && socket.waitForReadyRead(timeoutMs))
        response += socket.readAll();
    socket.disconnectFromServer();

    const int newline = response.indexOf('\n');
    const QJsonDocument document =
        QJsonDocument::fromJson(newline >= 0 ? response.left(newline) : response);
    if (!document.isObject())
        return false;

    const QJsonObject object = document.object();
    if (reply) {
        reply->ok = object.value(QStringLiteral("ok")).toBool();
        reply->exitCode = object.value(QStringLiteral("exitCode")).toInt(4);
        reply->output = object.value(QStringLiteral("output")).toString();
    }
    return true;
}

} // namespace kaeru
