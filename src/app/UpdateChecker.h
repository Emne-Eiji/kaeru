// Kaeru — GitHub Releases update check (WP-09)
//
// Checks the official repository's public Releases endpoint and compares the
// newest published stable release tag with the installed version.
//
// Release policy: drafts and prereleases are ignored. Only a published
// non-draft, non-prerelease release is eligible for comparison. A successful
// response with no eligible release is a valid "no published releases" result,
// not an error or an "unknown" state.
//
// This feature only reports availability and links to the release page; it
// never downloads or replaces packages. No credentials or tokens are used.
#pragma once

#include <QByteArray>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QUrl>

class QNetworkReply;

namespace kaeru {

class UpdateChecker final : public QObject {
    Q_OBJECT
public:
    enum class Outcome {
        UpdateAvailable,
        UpToDate,
        NoReleases,
        Error,
    };

    struct Result {
        Outcome outcome = Outcome::Error;
        QString currentVersion;
        QString latestVersion;
        QUrl releaseUrl;
        QString message;   // user-facing, honest status
        QString detail;    // technical detail for tooltips/logs (no secrets)
    };

    explicit UpdateChecker(QObject* parent = nullptr);

    void check(const QString& currentVersion);

    // Testable pure helpers.
    static int compareVersions(const QString& a, const QString& b);

    // Parses a single release object or a releases array. Arrays are the
    // normal GitHub response shape; objects are retained for compatibility
    // and focused tests.
    static Result parseLatestRelease(const QByteArray& json,
                                     const QString& currentVersion);

    // Parses the GitHub /releases array and selects the newest published
    // stable release.
    static Result parseReleases(const QByteArray& json,
                                const QString& currentVersion);

    // Classifies one HTTP response without performing network access.
    static Result parseHttpResponse(int status, const QByteArray& body,
                                    const QString& currentVersion);

signals:
    void finished(const kaeru::UpdateChecker::Result& result);

private:
    QNetworkAccessManager m_network;
    QNetworkReply* m_reply = nullptr;
};

} // namespace kaeru
