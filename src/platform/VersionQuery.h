// Kaeru — classify control-protocol version responses for single-instance
// upgrade handling.
//
// The pre-integration Windows build answers `status --json` but not the newer
// `__version__` command. Only its exact unknown-command reply identifies that
// legacy protocol. Transport failures, timeouts, malformed replies and other
// command errors must not enable same-version takeover.
#pragma once
#include "platform/SingleInstance.h"

#include <QByteArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>

#include <functional>

namespace kaeru {

struct VersionQueryResult {
    QString version;
    bool legacy = false;
};

// Sender signature for one control-protocol request.
using VersionQuerySender = std::function<bool(
    const QString& command, const QStringList& operands,
    const QVariantMap& options, ControlReply* reply, int timeoutMs)>;

// True only for the exact response emitted by the pre-handshake build:
// ok=false, exit code 2, and the unknown-command text for __version__.
inline bool isLegacyVersionReply(bool transportOk, const ControlReply& reply)
{
    return transportOk
        && !reply.ok
        && reply.exitCode == 2
        && reply.output == QStringLiteral("ERROR: unknown command '__version__'");
}

// Queries the modern handshake first; on an unsupported command, falls back
// to status --json for version reporting. The fallback supplies a version but
// never proves the process is legacy.
inline VersionQueryResult queryRunningVersion(const VersionQuerySender& send)
{
    VersionQueryResult result;

    ControlReply reply;
    const bool answered = send(QStringLiteral("__version__"), {}, {}, &reply, 1000);
    if (answered && reply.ok) {
        result.version = reply.output.trimmed();
        return result;
    }

    result.legacy = isLegacyVersionReply(answered, reply);

    QVariantMap options;
    options.insert(QStringLiteral("json"), true);
    ControlReply status;
    if (send(QStringLiteral("status"), { QStringLiteral("--json") },
             options, &status, 1000)
        && status.ok) {
        const QJsonDocument document = QJsonDocument::fromJson(status.output.toUtf8());
        if (document.isObject())
            result.version = document.object().value(QStringLiteral("version")).toString();
    }
    return result;
}

} // namespace kaeru
