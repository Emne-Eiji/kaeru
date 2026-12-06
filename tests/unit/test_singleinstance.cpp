// Kaeru unit tests — outdated-instance takeover guard.
#include "platform/SingleInstance.h"
#include "platform/VersionQuery.h"

#include <QtTest>

using namespace kaeru;

namespace {

class FakeSingleInstance final : public SingleInstance {
public:
    bool tryAcquire() override { return acquired; }
    bool activateExisting() override { return true; }
    QString runningVersion() override { return version; }
    bool runningVersionIsLegacy() const override { return legacy; }
    bool requestQuit() override
    {
        quitRequested = true;
        acquired = true; // the fake old instance exits on request
        return true;
    }

    bool acquired = false;
    QString version;
    bool legacy = false;
    bool quitRequested = false;
};

} // namespace

class TestSingleInstance final : public QObject {
    Q_OBJECT

private slots:
    void legacyReplyClassification_data()
    {
        QTest::addColumn<bool>("transportOk");
        QTest::addColumn<bool>("ok");
        QTest::addColumn<int>("exitCode");
        QTest::addColumn<QString>("output");
        QTest::addColumn<bool>("expected");

        QTest::newRow("modern")
            << true << true << 0 << QStringLiteral("0.3.0") << false;
        QTest::newRow("legacy-exact")
            << true << false << 2
            << QStringLiteral("ERROR: unknown command '__version__'") << true;
        QTest::newRow("connection-failure")
            << false << false << 0 << QString() << false;
        QTest::newRow("timeout-or-no-response")
            << false << false << 0 << QString() << false;
        QTest::newRow("malformed")
            << false << false << 0 << QString() << false;
        QTest::newRow("internal-error")
            << true << false << 4 << QStringLiteral("ERROR 4: failed") << false;
        QTest::newRow("different-command")
            << true << false << 2
            << QStringLiteral("ERROR: unknown command 'status'") << false;
        QTest::newRow("wrong-exit-code")
            << true << false << 3
            << QStringLiteral("ERROR: unknown command '__version__'") << false;
        QTest::newRow("success-with-error-text")
            << true << true << 2
            << QStringLiteral("ERROR: unknown command '__version__'") << false;
    }

    void legacyReplyClassification()
    {
        QFETCH(bool, transportOk);
        QFETCH(bool, ok);
        QFETCH(int, exitCode);
        QFETCH(QString, output);
        QFETCH(bool, expected);

        ControlReply reply;
        reply.ok = ok;
        reply.exitCode = exitCode;
        reply.output = output;
        QCOMPARE(isLegacyVersionReply(transportOk, reply), expected);
    }

    void modernVersionReplyUsesNoFallback()
    {
        bool statusQueried = false;
        const VersionQueryResult result = queryRunningVersion(
            [&statusQueried](const QString& command, const QStringList&,
                             const QVariantMap&, ControlReply* reply, int) {
                if (command == QStringLiteral("__version__")) {
                    reply->ok = true;
                    reply->output = QStringLiteral("0.3.0");
                    return true;
                }
                statusQueried = true;
                return false;
            });

        QCOMPARE(result.version, QStringLiteral("0.3.0"));
        QVERIFY(!result.legacy);
        QVERIFY(!statusQueried);
    }

    void explicitLegacyReplyMarksLegacyAndFallsBack()
    {
        QStringList calls;
        const VersionQueryResult result = queryRunningVersion(
            [&calls](const QString& command, const QStringList&,
                     const QVariantMap&, ControlReply* reply, int) {
                calls << command;
                if (command == QStringLiteral("__version__")) {
                    reply->ok = false;
                    reply->exitCode = 2;
                    reply->output = QStringLiteral(
                        "ERROR: unknown command '__version__'");
                    return true;
                }
                if (command == QStringLiteral("status")) {
                    reply->ok = true;
                    reply->output = QStringLiteral("{\"version\":\"0.3.0\"}");
                    return true;
                }
                return false;
            });

        QCOMPARE(result.version, QStringLiteral("0.3.0"));
        QVERIFY(result.legacy);
        QStringList expected;
        expected << QStringLiteral("__version__") << QStringLiteral("status");
        QCOMPARE(calls, expected);
    }

    void transportFailureRecoversVersionButIsNotLegacy()
    {
        QStringList calls;
        const VersionQueryResult result = queryRunningVersion(
            [&calls](const QString& command, const QStringList&,
                     const QVariantMap&, ControlReply* reply, int) {
                calls << command;
                if (command == QStringLiteral("__version__"))
                    return false; // connection/write timeout or no response
                if (command == QStringLiteral("status")) {
                    reply->ok = true;
                    reply->output = QStringLiteral("{\"version\":\"0.3.0\"}");
                    return true;
                }
                return false;
            });

        QCOMPARE(result.version, QStringLiteral("0.3.0"));
        QVERIFY(!result.legacy);
        QStringList expected;
        expected << QStringLiteral("__version__") << QStringLiteral("status");
        QCOMPARE(calls, expected);
    }

    void malformedProbeReplyIsNotLegacy()
    {
        const VersionQueryResult result = queryRunningVersion(
            [](const QString& command, const QStringList&, const QVariantMap&,
               ControlReply* reply, int) {
                if (command == QStringLiteral("__version__")) {
                    // sendCommand() returns false for a malformed/non-object
                    // response; this also covers an unexpected reply shape.
                    reply->ok = false;
                    reply->exitCode = 0;
                    reply->output = QStringLiteral("not-json");
                    return true;
                }
                if (command == QStringLiteral("status")) {
                    reply->ok = true;
                    reply->output = QStringLiteral("{\"version\":\"0.3.0\"}");
                    return true;
                }
                return false;
            });

        QCOMPARE(result.version, QStringLiteral("0.3.0"));
        QVERIFY(!result.legacy);
    }

    void internalErrorRecoversVersionButIsNotLegacy()
    {
        const VersionQueryResult result = queryRunningVersion(
            [](const QString& command, const QStringList&, const QVariantMap&,
               ControlReply* reply, int) {
                if (command == QStringLiteral("__version__")) {
                    reply->ok = false;
                    reply->exitCode = 4;
                    reply->output = QStringLiteral("ERROR 4: internal failure");
                    return true;
                }
                if (command == QStringLiteral("status")) {
                    reply->ok = true;
                    reply->output = QStringLiteral("{\"version\":\"0.3.0\"}");
                    return true;
                }
                return false;
            });

        QCOMPARE(result.version, QStringLiteral("0.3.0"));
        QVERIFY(!result.legacy);
    }

    void failedFallbackLeavesVersionUnknown()
    {
        const VersionQueryResult result = queryRunningVersion(
            [](const QString&, const QStringList&, const QVariantMap&,
               ControlReply*, int) {
                return false;
            });

        QVERIFY(result.version.isEmpty());
        QVERIFY(!result.legacy);
    }

    void takesOverWhenRunningVersionDiffers()
    {
        FakeSingleInstance instance;
        instance.acquired = false;
        instance.version = QStringLiteral("0.2.0");

        QVERIFY(instance.takeOverIfOutdated(QStringLiteral("0.3.0"), 100));
        QVERIFY(instance.quitRequested);
        QVERIFY(instance.acquired);
    }

    void leavesSameVersionAlone()
    {
        FakeSingleInstance instance;
        instance.acquired = false;
        instance.version = QStringLiteral("0.3.0");

        QVERIFY(!instance.takeOverIfOutdated(QStringLiteral("0.3.0"), 100));
        QVERIFY(!instance.quitRequested);
    }

    void takesOverSameVersionLegacyBuild()
    {
        FakeSingleInstance instance;
        instance.acquired = false;
        instance.version = QStringLiteral("0.3.0");
        instance.legacy = true;

        // An in-place upgrade can leave a same-version build with an older
        // control protocol running; it must not keep serving the new binary.
        QVERIFY(instance.takeOverIfOutdated(QStringLiteral("0.3.0"), 100));
        QVERIFY(instance.quitRequested);
        QVERIFY(instance.acquired);
    }

    void leavesUnknownVersionAlone()
    {
        FakeSingleInstance instance;
        instance.acquired = false;
        instance.version.clear();

        QVERIFY(!instance.takeOverIfOutdated(QStringLiteral("0.3.0"), 100));
        QVERIFY(!instance.quitRequested);
    }
};

QTEST_GUILESS_MAIN(TestSingleInstance)
#include "test_singleinstance.moc"
