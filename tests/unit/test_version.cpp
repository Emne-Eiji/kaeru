// Kaeru unit tests — single authoritative application version.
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
};

QTEST_GUILESS_MAIN(TestVersion)
#include "test_version.moc"
