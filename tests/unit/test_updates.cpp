// Kaeru unit tests — GitHub Releases update check (WP-09)
#include "app/UpdateChecker.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

using namespace kaeru;

namespace {

QJsonObject release(const QString& tag, const QString& url,
                    bool draft = false, bool prerelease = false)
{
    QJsonObject object;
    object.insert(QStringLiteral("tag_name"), tag);
    object.insert(QStringLiteral("html_url"), url);
    object.insert(QStringLiteral("draft"), draft);
    object.insert(QStringLiteral("prerelease"), prerelease);
    return object;
}

} // namespace

class TestUpdates final : public QObject {
    Q_OBJECT

private slots:
    void versionComparison_data()
    {
        QTest::addColumn<QString>("a");
        QTest::addColumn<QString>("b");
        QTest::addColumn<int>("expected");

        QTest::newRow("equal") << QStringLiteral("0.3.1") << QStringLiteral("0.3.1") << 0;
        QTest::newRow("v-prefix") << QStringLiteral("v0.3.1") << QStringLiteral("0.3.1") << 0;
        QTest::newRow("newer-patch") << QStringLiteral("0.3.2") << QStringLiteral("0.3.1") << 1;
        QTest::newRow("older-patch") << QStringLiteral("0.3.0") << QStringLiteral("0.3.1") << -1;
        QTest::newRow("numeric-minor") << QStringLiteral("0.10.0") << QStringLiteral("0.9.9") << 1;
        QTest::newRow("shorter") << QStringLiteral("1.0") << QStringLiteral("1.0.0") << 0;
        QTest::newRow("prerelease-suffix") << QStringLiteral("0.3.1-beta") << QStringLiteral("0.3.1") << 0;
    }

    void versionComparison()
    {
        QFETCH(QString, a);
        QFETCH(QString, b);
        QFETCH(int, expected);
        QCOMPARE(UpdateChecker::compareVersions(a, b), expected);
    }

    void newerReleaseIsReported()
    {
        QJsonArray releases;
        releases.append(release(QStringLiteral("v0.3.1"),
                                QStringLiteral("https://github.com/Emne-Eiji/kaeru/releases/tag/v0.3.1")));
        const UpdateChecker::Result r = UpdateChecker::parseReleases(
            QJsonDocument(releases).toJson(), QStringLiteral("0.3.0"));
        QCOMPARE(r.outcome, UpdateChecker::Outcome::UpdateAvailable);
        QCOMPARE(r.latestVersion, QStringLiteral("0.3.1"));
        QCOMPARE(r.currentVersion, QStringLiteral("0.3.0"));
        QCOMPARE(r.message,
                 QStringLiteral("A newer version is available: 0.3.1 (you have 0.3.0)."));
        QCOMPARE(r.releaseUrl.host(), QStringLiteral("github.com"));
    }

    void currentReleaseIsReportedAsUpToDate()
    {
        QJsonArray releases;
        releases.append(release(QStringLiteral("v0.3.1"),
                                QStringLiteral("https://github.com/Emne-Eiji/kaeru/releases/tag/v0.3.1")));
        const UpdateChecker::Result r = UpdateChecker::parseReleases(
            QJsonDocument(releases).toJson(), QStringLiteral("0.3.1"));
        QCOMPARE(r.outcome, UpdateChecker::Outcome::UpToDate);
        QCOMPARE(r.message, QStringLiteral("You're up to date."));
    }

    void emptyReleaseListIsAValidResult()
    {
        const UpdateChecker::Result r = UpdateChecker::parseReleases(
            QByteArray("[]"), QStringLiteral("0.3.1"));
        QCOMPARE(r.outcome, UpdateChecker::Outcome::NoReleases);
        QCOMPARE(r.message, QStringLiteral("No published releases are available yet."));
        QVERIFY(!r.message.contains(QStringLiteral("up to date"), Qt::CaseInsensitive));
    }

    void onlyDraftsAndPrereleasesMeansNoPublishedRelease()
    {
        QJsonArray releases;
        releases.append(release(QStringLiteral("v0.4.0-beta"),
                                QStringLiteral("https://github.com/Emne-Eiji/kaeru/releases/tag/v0.4.0-beta"),
                                false, true));
        releases.append(release(QStringLiteral("v0.5.0"),
                                QStringLiteral("https://github.com/Emne-Eiji/kaeru/releases/tag/v0.5.0"),
                                true, false));
        const UpdateChecker::Result r = UpdateChecker::parseReleases(
            QJsonDocument(releases).toJson(), QStringLiteral("0.3.1"));
        QCOMPARE(r.outcome, UpdateChecker::Outcome::NoReleases);
        QCOMPARE(r.message, QStringLiteral("No published releases are available yet."));
    }

    void prereleaseObjectIsNotApplicable()
    {
        const QJsonObject object = release(
            QStringLiteral("v0.3.1-beta"),
            QStringLiteral("https://github.com/Emne-Eiji/kaeru/releases/tag/v0.3.1-beta"),
            false, true);
        const UpdateChecker::Result r = UpdateChecker::parseLatestRelease(
            QJsonDocument(object).toJson(), QStringLiteral("0.3.1"));
        QCOMPARE(r.outcome, UpdateChecker::Outcome::NoReleases);
        QCOMPARE(r.message, QStringLiteral("No published releases are available yet."));
    }

    void malformedOrUnexpectedResponsesAreFailures()
    {
        const QByteArray badData[] = {
            QByteArray("not json"),
            QByteArray("{}"),
            QByteArray("[true]"),
            QByteArray("{\"message\":\"API rate limit exceeded\"}"),
            QByteArray("[{\"tag_name\":\"garbage\",\"html_url\":\"https://example.com\"}]"),
            QByteArray("[{\"tag_name\":\"v9.9.9\",\"html_url\":\"not a url\"}]"),
        };
        for (const QByteArray& data : badData) {
            const UpdateChecker::Result r =
                UpdateChecker::parseLatestRelease(data, QStringLiteral("0.3.1"));
            QCOMPARE(r.outcome, UpdateChecker::Outcome::Error);
            QCOMPARE(r.message, QStringLiteral("Couldn't check for updates. Try again."));
            QVERIFY(!r.message.contains(QStringLiteral("up to date"), Qt::CaseInsensitive));
        }
    }

    void httpStatusClassification()
    {
        using Outcome = UpdateChecker::Outcome;

        QCOMPARE(UpdateChecker::parseHttpResponse(200, QByteArray("[]"), QStringLiteral("0.3.1")).outcome,
                 Outcome::NoReleases);
        QCOMPARE(UpdateChecker::parseHttpResponse(403, QByteArray("{}"), QStringLiteral("0.3.1")).outcome,
                 Outcome::Error);
        QCOMPARE(UpdateChecker::parseHttpResponse(404, QByteArray("{}"), QStringLiteral("0.3.1")).outcome,
                 Outcome::Error);
        QCOMPARE(UpdateChecker::parseHttpResponse(500, QByteArray("{}"), QStringLiteral("0.3.1")).outcome,
                 Outcome::Error);
        QCOMPARE(UpdateChecker::parseHttpResponse(200, QByteArray("not json"), QStringLiteral("0.3.1")).outcome,
                 Outcome::Error);

        const UpdateChecker::Result noReleases =
            UpdateChecker::parseHttpResponse(200, QByteArray("[]"), QStringLiteral("0.3.1"));
        QCOMPARE(noReleases.message,
                 QStringLiteral("No published releases are available yet."));
        const UpdateChecker::Result failure =
            UpdateChecker::parseHttpResponse(500, QByteArray("{}"), QStringLiteral("0.3.1"));
        QCOMPARE(failure.message,
                 QStringLiteral("Couldn't check for updates. Try again."));
        QVERIFY(!failure.detail.isEmpty());
    }
};

QTEST_MAIN(TestUpdates)
#include "test_updates.moc"
