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
