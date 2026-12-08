// Kaeru unit tests — outdated-instance takeover guard.
#include "platform/SingleInstance.h"

#include <QtTest>

using namespace kaeru;

namespace {

class FakeSingleInstance final : public SingleInstance {
public:
    bool tryAcquire() override { return acquired; }
    bool activateExisting() override { return true; }
    QString runningVersion() override { return version; }
    bool requestQuit() override
    {
        quitRequested = true;
        if (exitOnQuit)
            acquired = true; // the fake running instance exits on request
        return true;
    }

    bool acquired = false;
    bool exitOnQuit = true;
    QString version;
    bool quitRequested = false;
};

} // namespace

class TestSingleInstance final : public QObject {
    Q_OBJECT

private slots:
    void takesOverOlderVersion()
    {
        FakeSingleInstance instance;
        instance.acquired = false;
        instance.version = QStringLiteral("0.3.0");

        QVERIFY(instance.takeOverIfOutdated(QStringLiteral("0.3.1"), 100));
        QVERIFY(instance.quitRequested);
        QVERIFY(instance.acquired);
    }

    void takesOverOlderVersionWithFewerComponents()
    {
        FakeSingleInstance instance;
        instance.acquired = false;
        instance.version = QStringLiteral("0.3");

        QVERIFY(instance.takeOverIfOutdated(QStringLiteral("0.3.1"), 100));
        QVERIFY(instance.quitRequested);
        QVERIFY(instance.acquired);
    }

    void leavesSameVersionAlone()
    {
        FakeSingleInstance instance;
        instance.acquired = false;
        instance.version = QStringLiteral("0.3.1");

        QVERIFY(!instance.takeOverIfOutdated(QStringLiteral("0.3.1"), 100));
        QVERIFY(!instance.quitRequested);
    }

    void leavesNewerVersionAlone()
    {
        FakeSingleInstance instance;
        instance.acquired = false;
        instance.version = QStringLiteral("0.3.1");

        // An older launch must not displace a newer primary.
        QVERIFY(!instance.takeOverIfOutdated(QStringLiteral("0.3.0"), 100));
        QVERIFY(!instance.quitRequested);
    }

    void leavesNewerPatchAlone()
    {
        FakeSingleInstance instance;
        instance.acquired = false;
        instance.version = QStringLiteral("0.3.2");

        QVERIFY(!instance.takeOverIfOutdated(QStringLiteral("0.3.1"), 100));
        QVERIFY(!instance.quitRequested);
    }

    void leavesUnknownVersionAlone()
    {
        FakeSingleInstance instance;
        instance.acquired = false;
        instance.version.clear();

        QVERIFY(!instance.takeOverIfOutdated(QStringLiteral("0.3.1"), 100));
        QVERIFY(!instance.quitRequested);
    }

    void failedTakeoverReturnsFalseWithoutLock()
    {
        FakeSingleInstance instance;
        instance.acquired = false;
        instance.exitOnQuit = false;
        instance.version = QStringLiteral("0.3.0");

        QVERIFY(!instance.takeOverIfOutdated(QStringLiteral("0.3.1"), 100));
        QVERIFY(instance.quitRequested);
        QVERIFY(!instance.acquired);
    }
};

QTEST_GUILESS_MAIN(TestSingleInstance)
#include "test_singleinstance.moc"
