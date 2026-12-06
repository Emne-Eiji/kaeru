// Kaeru unit tests — single authoritative application version and ordering.
#include "core/Version.h"

#include <QtTest>

using namespace kaeru;

class TestVersion final : public QObject {
    Q_OBJECT

private slots:
    void matchesConfiguredProjectVersion()
    {
        QVERIFY2(!applicationVersion().isEmpty(),
                 "applicationVersion() must not be empty");
#ifdef KAERU_TEST_EXPECTED_VERSION
        QCOMPARE(applicationVersion(),
                 QStringLiteral(KAERU_TEST_EXPECTED_VERSION));
#else
        QSKIP("KAERU_TEST_EXPECTED_VERSION not provided by the build");
#endif
    }

    void versionOrdering_data()
    {
        QTest::addColumn<QString>("a");
        QTest::addColumn<QString>("b");
        QTest::addColumn<int>("expected");

        QTest::newRow("older-patch")
            << QStringLiteral("0.3.0") << QStringLiteral("0.3.1") << -1;
        QTest::newRow("equal")
            << QStringLiteral("0.3.1") << QStringLiteral("0.3.1") << 0;
        QTest::newRow("newer-patch")
            << QStringLiteral("0.3.1") << QStringLiteral("0.3.0") << 1;
        QTest::newRow("v-prefix")
            << QStringLiteral("v0.3.1") << QStringLiteral("0.3.1") << 0;
        QTest::newRow("numeric-minor")
            << QStringLiteral("0.10.0") << QStringLiteral("0.9.9") << 1;
        QTest::newRow("shorter")
            << QStringLiteral("1.0") << QStringLiteral("1.0.0") << 0;
        QTest::newRow("prerelease-suffix")
            << QStringLiteral("0.3.1-beta") << QStringLiteral("0.3.1") << 0;
        QTest::newRow("invalid-input-is-not-newer")
            << QStringLiteral("unknown") << QStringLiteral("0.3.1") << 0;
    }

    void versionOrdering()
    {
        QFETCH(QString, a);
        QFETCH(QString, b);
        QFETCH(int, expected);
        QCOMPARE(compareVersions(a, b), expected);
        QCOMPARE(compareVersions(b, a), -expected);
    }
};

QTEST_GUILESS_MAIN(TestVersion)
#include "test_version.moc"
