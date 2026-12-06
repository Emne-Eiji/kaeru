#include "UpdateChecker.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>

#include <algorithm>

namespace kaeru {

namespace {

const char* kReleasesUrl =
    "https://api.github.com/repos/Emne-Eiji/kaeru/releases?per_page=30";

QString noReleasesMessage()
{
    return QCoreApplication::translate("UpdateChecker",
        "No published releases are available yet.");
}

QString upToDateMessage()
{
    return QCoreApplication::translate("UpdateChecker",
        "You're up to date.");
}

QString errorMessage()
{
    return QCoreApplication::translate("UpdateChecker",
        "Couldn't check for updates. Try again.");
}

QString updateAvailableMessage(const QString& latest, const QString& current)
{
    return QCoreApplication::translate("UpdateChecker",
        "A newer version is available: %1 (you have %2).")
        .arg(latest, current);
}

bool versionParts(const QString& version, QList<int>* parts)
{
    QString s = version.trimmed();
    if (s.startsWith(QLatin1Char('v')) || s.startsWith(QLatin1Char('V')))
        s.remove(0, 1);
    const int dash = s.indexOf(QLatin1Char('-'));
    const int plus = s.indexOf(QLatin1Char('+'));
    int cut = -1;
    if (dash >= 0 && plus >= 0)
        cut = qMin(dash, plus);
    else if (dash >= 0)
        cut = dash;
    else if (plus >= 0)
        cut = plus;
    if (cut >= 0)
        s = s.left(cut);
    if (s.isEmpty())
        return false;
    const QStringList pieces = s.split(QLatin1Char('.'));
    for (const QString& piece : pieces) {
        if (piece.isEmpty())
            return false;
        bool ok = false;
        const int value = piece.toInt(&ok);
        if (!ok || value < 0)
            return false;
        parts->append(value);
    }
    return !parts->isEmpty();
}

QString releaseVersion(const QString& tag)
{
    QString version = tag.trimmed();
    if (version.startsWith(QLatin1Char('v')) || version.startsWith(QLatin1Char('V')))
        version.remove(0, 1);
    return version;
}

bool parseReleaseObject(const QJsonObject& object, QString* latestVersion,
                        QUrl* releaseUrl, QString* detail)
{
    const QString tag = object.value(QStringLiteral("tag_name")).toString().trimmed();
    QList<int> ignored;
    if (tag.isEmpty() || !versionParts(tag, &ignored)) {
        *detail = QStringLiteral("The release response has no usable version tag.");
        return false;
    }

    const QUrl url(object.value(QStringLiteral("html_url")).toString());
    if (!url.isValid()
        || (url.scheme() != QStringLiteral("https")
            && url.scheme() != QStringLiteral("http"))) {
        *detail = QStringLiteral("The release response has no usable release URL.");
        return false;
    }

    *latestVersion = releaseVersion(tag);
    *releaseUrl = url;
    return true;
}

UpdateChecker::Result evaluateRelease(const QJsonObject& object,
                                      const QString& currentVersion)
{
    UpdateChecker::Result result;
    result.currentVersion = currentVersion;

    QString latest;
    QUrl url;
    QString detail;
    if (!parseReleaseObject(object, &latest, &url, &detail)) {
        result.outcome = UpdateChecker::Outcome::Error;
        result.message = errorMessage();
        result.detail = detail;
        return result;
    }

    QList<int> currentParts;
    if (!versionParts(currentVersion, &currentParts)) {
        result.outcome = UpdateChecker::Outcome::Error;
        result.message = errorMessage();
        result.detail = QStringLiteral("The installed version could not be compared.");
        return result;
    }

    result.latestVersion = latest;
    result.releaseUrl = url;

    if (UpdateChecker::compareVersions(latest, currentVersion) > 0) {
        result.outcome = UpdateChecker::Outcome::UpdateAvailable;
        result.message = updateAvailableMessage(latest, currentVersion);
    } else {
        result.outcome = UpdateChecker::Outcome::UpToDate;
        result.message = upToDateMessage();
    }
    return result;
}

} // namespace

UpdateChecker::UpdateChecker(QObject* parent)
    : QObject(parent)
{
}

int UpdateChecker::compareVersions(const QString& a, const QString& b)
{
    QList<int> pa;
    QList<int> pb;
    if (!versionParts(a, &pa) || !versionParts(b, &pb))
        return 0;
    const int count = std::max(pa.size(), pb.size());
    for (int i = 0; i < count; ++i) {
        const int va = i < pa.size() ? pa.at(i) : 0;
        const int vb = i < pb.size() ? pb.at(i) : 0;
        if (va < vb)
            return -1;
        if (va > vb)
            return 1;
    }
    return 0;
}

UpdateChecker::Result UpdateChecker::parseReleases(const QByteArray& json,
                                                   const QString& currentVersion)
{
    Result result;
    result.currentVersion = currentVersion;

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isArray()) {
        result.outcome = Outcome::Error;
        result.message = errorMessage();
        result.detail = QStringLiteral("Malformed GitHub releases response: %1")
                            .arg(parseError.errorString());
        return result;
    }

    const QJsonArray releases = doc.array();
    for (const QJsonValue& value : releases) {
        if (!value.isObject()) {
            result.outcome = Outcome::Error;
            result.message = errorMessage();
            result.detail = QStringLiteral("The releases response contains a non-object entry.");
            return result;
        }

        const QJsonObject object = value.toObject();
        // Project policy: drafts and prereleases are not published stable
        // releases, so they never drive update advice.
        if (object.value(QStringLiteral("draft")).toBool()
            || object.value(QStringLiteral("prerelease")).toBool()) {
            continue;
        }

        // GitHub returns releases newest first. The first eligible stable
        // release is therefore the one to compare.
        return evaluateRelease(object, currentVersion);
    }

    result.outcome = Outcome::NoReleases;
    result.message = noReleasesMessage();
    result.detail = QStringLiteral(
        "No published stable release was found; drafts and prereleases are "
        "ignored by policy.");
    return result;
}

UpdateChecker::Result UpdateChecker::parseLatestRelease(const QByteArray& json,
                                                        const QString& currentVersion)
{
    Result result;
    result.currentVersion = currentVersion;

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        result.outcome = Outcome::Error;
        result.message = errorMessage();
        result.detail = QStringLiteral("Malformed GitHub response: %1")
                            .arg(parseError.errorString());
        return result;
    }

    if (doc.isArray())
        return parseReleases(json, currentVersion);

    if (!doc.isObject()) {
        result.outcome = Outcome::Error;
        result.message = errorMessage();
        result.detail = QStringLiteral("Malformed GitHub response: expected an object or array.");
        return result;
    }

    const QJsonObject object = doc.object();
    if (object.value(QStringLiteral("draft")).toBool()
        || object.value(QStringLiteral("prerelease")).toBool()) {
        result.outcome = Outcome::NoReleases;
        result.message = noReleasesMessage();
        result.detail = QStringLiteral("The latest release is a draft or prerelease.");
        return result;
    }

    return evaluateRelease(object, currentVersion);
}

UpdateChecker::Result UpdateChecker::parseHttpResponse(int status,
                                                       const QByteArray& body,
                                                       const QString& currentVersion)
{
    Result result;
    result.currentVersion = currentVersion;

    if (status == 200)
        return parseReleases(body, currentVersion);

    if (status == 0) {
        result.outcome = Outcome::Error;
        result.message = errorMessage();
        result.detail = QStringLiteral("No HTTP response was received.");
        return result;
    }

    if (status == 403 || status == 429) {
        result.outcome = Outcome::Error;
        result.message = errorMessage();
        result.detail = QStringLiteral(
            "GitHub's public API is rate-limited or refused the request (HTTP %1).")
            .arg(status);
        return result;
    }

    result.outcome = Outcome::Error;
    result.message = errorMessage();
    if (status == 404)
        result.detail = QStringLiteral("GitHub returned 404 for the releases endpoint.");
    else
        result.detail = QStringLiteral("GitHub returned HTTP %1.").arg(status);
    return result;
}

void UpdateChecker::check(const QString& currentVersion)
{
    if (m_reply) {
        m_reply->abort();
        m_reply->deleteLater();
        m_reply = nullptr;
    }

    QNetworkRequest request(QUrl(QString::fromLatin1(kReleasesUrl)));
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("Kaeru/%1").arg(currentVersion));
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setRawHeader("X-GitHub-Api-Version", "2022-11-28");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);

    m_reply = m_network.get(request);
    m_reply->setProperty("currentVersion", currentVersion);

    // Qt 6.2 has no request transfer timeout; abort an unresponsive check.
    QTimer::singleShot(15000, m_reply, [reply = m_reply] {
        if (reply && reply->isRunning())
            reply->abort();
    });

    connect(m_reply, &QNetworkReply::finished, this, [this] {
        QNetworkReply* reply = m_reply;
        if (!reply)
            return;
        m_reply = nullptr;
        reply->deleteLater();

        const QString current = reply->property("currentVersion").toString();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        Result result;
        result.currentVersion = current;

        if (reply->error() == QNetworkReply::OperationCanceledError) {
            result.outcome = Outcome::Error;
            result.message = errorMessage();
            result.detail = tr("The update check timed out.");
        } else if (status == 0) {
            result.outcome = Outcome::Error;
            result.message = errorMessage();
            result.detail = reply->error() == QNetworkReply::NoError
                ? tr("No HTTP response was received.")
                : reply->errorString();
        } else {
            result = parseHttpResponse(status, reply->readAll(), current);
        }

        emit finished(result);
    });
}

} // namespace kaeru
