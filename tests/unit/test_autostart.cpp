// Kaeru unit tests — Windows per-user autostart (HKCU Run + StartupApproved).
// Uses scratch registry keys, never the real Run key, so running the suite
// cannot change whether Kaeru starts with the user's Windows session.
#include "platform/windows/WindowsAutostartBackend.h"

#include <QDir>
#include <QTemporaryDir>
#include <QtTest>

#include <windows.h>

using namespace kaeru;

namespace {

const wchar_t* kRunKey = L"Software\\KaeruTest\\Run";
const wchar_t* kApprovedKey = L"Software\\KaeruTest\\StartupApproved\\Run";
const wchar_t* kValueName = L"Kaeru";

void removeTree(const wchar_t* key)
{
    RegDeleteTreeW(HKEY_CURRENT_USER, key);
}

QString runValue()
{
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKey, 0, KEY_READ, &key) != ERROR_SUCCESS)
        return QString();
    wchar_t buffer[2048] = {};
    DWORD bytes = sizeof(buffer);
    DWORD type = 0;
    const LONG status = RegQueryValueExW(key, kValueName, nullptr, &type,
                                         reinterpret_cast<BYTE*>(buffer), &bytes);
    RegCloseKey(key);
    if (status != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ))
        return QString();
    return QString::fromWCharArray(buffer);
}

void writeRunValue(const QString& value)
{
    HKEY key = nullptr;
    QVERIFY(RegCreateKeyExW(HKEY_CURRENT_USER, kRunKey, 0, nullptr, 0,
                            KEY_SET_VALUE, nullptr, &key, nullptr)
            == ERROR_SUCCESS);
    const std::wstring text = value.toStdWString();
    const LONG status = RegSetValueExW(
        key, kValueName, 0, REG_SZ, reinterpret_cast<const BYTE*>(text.c_str()),
        static_cast<DWORD>((text.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(key);
    QVERIFY(status == ERROR_SUCCESS);
}

void writeApprovedDisabled()
{
    HKEY key = nullptr;
    QVERIFY(RegCreateKeyExW(HKEY_CURRENT_USER, kApprovedKey, 0, nullptr, 0,
                            KEY_SET_VALUE, nullptr, &key, nullptr)
            == ERROR_SUCCESS);
    QByteArray bytes(12, '\0');
    bytes[0] = char(0x03);
    const LONG status = RegSetValueExW(
        key, kValueName, 0, REG_BINARY, reinterpret_cast<const BYTE*>(bytes.constData()),
        static_cast<DWORD>(bytes.size()));
    RegCloseKey(key);
    QVERIFY(status == ERROR_SUCCESS);
}

bool approvedHasValue()
{
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kApprovedKey, 0, KEY_READ, &key) != ERROR_SUCCESS)
        return false;
    wchar_t buffer[64] = {};
    DWORD bytes = sizeof(buffer);
    DWORD type = 0;
    const LONG status = RegQueryValueExW(key, kValueName, nullptr, &type,
                                         reinterpret_cast<BYTE*>(buffer), &bytes);
    RegCloseKey(key);
    return status == ERROR_SUCCESS;
}

} // namespace

class TestAutostart final : public QObject {
    Q_OBJECT

public:
    explicit TestAutostart(QObject* parent = nullptr) : QObject(parent) {}

private slots:
    void initTestCase()
    {
        QVERIFY(m_home.isValid());
        qputenv("KAERU_TEST_HOME", m_home.path().toUtf8());
        qputenv("KAERU_AUTOSTART_RUN_KEY",
                QString::fromWCharArray(kRunKey).toUtf8());
        qputenv("KAERU_AUTOSTART_APPROVED_KEY",
                QString::fromWCharArray(kApprovedKey).toUtf8());
        removeTree(kRunKey);
        removeTree(kApprovedKey);
    }

    void cleanupTestCase()
    {
        removeTree(kRunKey);
        removeTree(kApprovedKey);
        qunsetenv("KAERU_AUTOSTART_RUN_KEY");
        qunsetenv("KAERU_AUTOSTART_APPROVED_KEY");
    }

    void disabledByDefault()
    {
        WindowsAutostartBackend backend;
        QCOMPARE(backend.state(), AutostartBackend::State::Disabled);
        QVERIFY(!backend.isEnabled());
    }

    void enableWritesQuotedPathAndArguments()
    {
        WindowsAutostartBackend backend;
        QVERIFY2(backend.enable(QStringLiteral("--background --awake-on-login")),
                 qPrintable(backend.lastError()));
        QCOMPARE(backend.state(), AutostartBackend::State::Enabled);

        const QString value = runValue();
        QVERIFY2(value.startsWith(QLatin1Char('"')),
                 "the executable path must be quoted so spaces are safe");
        const QString expected =
            QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
        QVERIFY(value.contains(expected, Qt::CaseInsensitive));
        QVERIFY(value.endsWith(QStringLiteral("--background --awake-on-login")));
        QVERIFY(backend.entryPath().contains(QString::fromWCharArray(kRunKey)));
    }

    void windowsDisableIsReportedHonestly()
    {
        writeApprovedDisabled();

        WindowsAutostartBackend backend;
        QCOMPARE(backend.state(), AutostartBackend::State::DisabledBySystem);
        QVERIFY(!backend.isEnabled());
        QVERIFY(backend.statusDetail().contains(QStringLiteral("Startup")));
    }

    void repairClearsWindowsDisable()
    {
        WindowsAutostartBackend backend;
        QVERIFY2(backend.repair(QStringLiteral("--background")), qPrintable(backend.lastError()));
        QCOMPARE(backend.state(), AutostartBackend::State::Enabled);
        QVERIFY(!approvedHasValue());
    }

    void staleEntryIsReported()
    {
        writeRunValue(QStringLiteral("\"C:\\Old\\Kaeru\\kaeru.exe\" --background"));

        WindowsAutostartBackend backend;
        QCOMPARE(backend.state(), AutostartBackend::State::StaleEntry);
        QVERIFY(backend.statusDetail().contains(QStringLiteral("different copy")));
    }

    void disableRemovesEntryAndApproval()
    {
        WindowsAutostartBackend backend;
        QVERIFY(backend.disable());
        QCOMPARE(backend.state(), AutostartBackend::State::Disabled);
        QVERIFY(runValue().isEmpty());
        QVERIFY(!approvedHasValue());
    }

private:
    QTemporaryDir m_home;
};

QTEST_GUILESS_MAIN(TestAutostart)
#include "test_autostart.moc"
