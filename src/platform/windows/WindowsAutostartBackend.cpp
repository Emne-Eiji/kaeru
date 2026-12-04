#include "WindowsAutostartBackend.h"
#include "WindowsUtil.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

#include <windows.h>

#include <vector>

namespace kaeru {

namespace {

const wchar_t* kDefaultRunKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
const wchar_t* kDefaultApprovedKey =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
const wchar_t* kValueName = L"Kaeru";

// Tests may point the adapter at a scratch key. The override is ignored
// outside KAERU_TEST_HOME so a stray environment variable can never redirect
// the user's real autostart entry.
QString keyPath(const wchar_t* fallback, const char* envName)
{
    if (!qEnvironmentVariableIsEmpty("KAERU_TEST_HOME")) {
        const QString override = qEnvironmentVariable(envName);
        if (!override.isEmpty())
            return override;
    }
    return QString::fromWCharArray(fallback);
}

QString runKeyPath() { return keyPath(kDefaultRunKey, "KAERU_AUTOSTART_RUN_KEY"); }
QString approvedKeyPath()
{
    return keyPath(kDefaultApprovedKey, "KAERU_AUTOSTART_APPROVED_KEY");
}

bool readString(const QString& subKey, const QString& name, QString* value)
{
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, subKey.toStdWString().c_str(), 0,
                      KEY_READ | KEY_WOW64_64KEY, &key)
        != ERROR_SUCCESS)
        return false;

    DWORD type = 0;
    DWORD bytes = 0;
    LONG status = RegQueryValueExW(key, name.toStdWString().c_str(), nullptr, &type,
                                   nullptr, &bytes);
    if (status != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ)
        || bytes == 0) {
        RegCloseKey(key);
        return false;
    }

    std::vector<wchar_t> buffer(bytes / sizeof(wchar_t) + 1, L'\0');
    status = RegQueryValueExW(key, name.toStdWString().c_str(), nullptr, &type,
                              reinterpret_cast<LPBYTE>(buffer.data()), &bytes);
    RegCloseKey(key);
    if (status != ERROR_SUCCESS)
        return false;
    buffer.back() = L'\0';
    *value = QString::fromWCharArray(buffer.data()).trimmed();
    return true;
}

bool writeString(const QString& subKey, const QString& name, const QString& value,
                 QString* error)
{
    HKEY key = nullptr;
    LONG status = RegCreateKeyExW(HKEY_CURRENT_USER, subKey.toStdWString().c_str(), 0,
                                  nullptr, 0, KEY_SET_VALUE | KEY_WOW64_64KEY, nullptr,
                                  &key, nullptr);
    if (status != ERROR_SUCCESS) {
        *error = QStringLiteral("Cannot open the startup registry key: %1")
                     .arg(win::errorMessage(static_cast<DWORD>(status)));
        return false;
    }
    const std::wstring wide = value.toStdWString();
    status = RegSetValueExW(key, name.toStdWString().c_str(), 0, REG_SZ,
                            reinterpret_cast<const BYTE*>(wide.c_str()),
                            static_cast<DWORD>((wide.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(key);
    if (status != ERROR_SUCCESS) {
        *error = QStringLiteral("Cannot write the startup entry: %1")
                     .arg(win::errorMessage(static_cast<DWORD>(status)));
        return false;
    }
    return true;
}

void deleteValue(const QString& subKey, const QString& name)
{
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, subKey.toStdWString().c_str(), 0,
                      KEY_SET_VALUE | KEY_WOW64_64KEY, &key)
        != ERROR_SUCCESS)
        return;
    RegDeleteValueW(key, name.toStdWString().c_str());
    RegCloseKey(key);
}

bool readApprovedDisabled()
{
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, approvedKeyPath().toStdWString().c_str(), 0,
                      KEY_READ | KEY_WOW64_64KEY, &key)
        != ERROR_SUCCESS)
        return false;

    BYTE buffer[64] = {};
    DWORD bytes = sizeof(buffer);
    DWORD type = 0;
    const LONG status = RegQueryValueExW(key, kValueName, nullptr, &type, buffer, &bytes);
    RegCloseKey(key);
    if (status != ERROR_SUCCESS || bytes == 0)
        return false;
    // Undocumented format; the low bit of the first byte is the reliable
    // disabled marker (0x03/0x07 disabled, 0x02/0x06 enabled).
    return (buffer[0] & 0x01) != 0;
}

// First token of a Run command line, quoted or not.
QString executableFromCommandLine(const QString& commandLine)
{
    const QString text = commandLine.trimmed();
    if (text.isEmpty())
        return QString();
    if (text.startsWith(QLatin1Char('"'))) {
        const int end = text.indexOf(QLatin1Char('"'), 1);
        return end > 1 ? text.mid(1, end - 1) : QString();
    }
    const int space = text.indexOf(QLatin1Char(' '));
    return space > 0 ? text.left(space) : text;
}

QString currentExecutable()
{
    return QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
}

} // namespace

WindowsAutostartBackend::WindowsAutostartBackend(QObject* parent)
    : AutostartBackend(parent)
{
}

QString WindowsAutostartBackend::commandLine(const QString& extraArgs) const
{
    QString args = extraArgs.trimmed();
    if (args.isEmpty())
        args = QStringLiteral("--background");
    return QStringLiteral("\"%1\" %2").arg(currentExecutable(), args);
}

bool WindowsAutostartBackend::readRunValue(QString* value) const
{
    return readString(runKeyPath(), QStringLiteral("Kaeru"), value);
}

bool WindowsAutostartBackend::runValueMatches(const QString& value) const
{
    const QString listed = executableFromCommandLine(value);
    if (listed.isEmpty())
        return false;
    const QFileInfo a(listed);
    const QFileInfo b(currentExecutable());
    const QString canonicalA = a.canonicalFilePath();
    const QString canonicalB = b.canonicalFilePath();
    if (!canonicalA.isEmpty() && !canonicalB.isEmpty())
        return QString::compare(QDir::toNativeSeparators(canonicalA),
                                QDir::toNativeSeparators(canonicalB),
                                Qt::CaseInsensitive)
            == 0;
    return QString::compare(QDir::toNativeSeparators(QDir::cleanPath(listed)),
                            QDir::toNativeSeparators(QDir::cleanPath(currentExecutable())),
                            Qt::CaseInsensitive)
        == 0;
}

bool WindowsAutostartBackend::startupApprovedDisabled() const
{
    return readApprovedDisabled();
}

void WindowsAutostartBackend::clearStartupApproved()
{
    deleteValue(approvedKeyPath(), QStringLiteral("Kaeru"));
}

AutostartBackend::State WindowsAutostartBackend::state() const
{
    m_lastError.clear();
    QString value;
    if (!readRunValue(&value))
        return State::Disabled;
    if (!runValueMatches(value))
        return State::StaleEntry;
    if (startupApprovedDisabled())
        return State::DisabledBySystem;
    return State::Enabled;
}

bool WindowsAutostartBackend::isEnabled() const
{
    return state() == State::Enabled;
}

bool WindowsAutostartBackend::enable(const QString& extraArgs)
{
    m_lastError.clear();
    if (!writeString(runKeyPath(), QStringLiteral("Kaeru"), commandLine(extraArgs),
                     &m_lastError))
        return false;
    // A previous Task Manager disable must not silently block the new entry.
    clearStartupApproved();
    return true;
}

bool WindowsAutostartBackend::disable()
{
    m_lastError.clear();
    deleteValue(runKeyPath(), QStringLiteral("Kaeru"));
    clearStartupApproved();
    return true;
}

bool WindowsAutostartBackend::repair(const QString& extraArgs)
{
    return enable(extraArgs);
}

QString WindowsAutostartBackend::entryPath() const
{
    return QStringLiteral("HKEY_CURRENT_USER\\%1\\Kaeru").arg(runKeyPath());
}

QString WindowsAutostartBackend::statusDetail() const
{
    switch (state()) {
    case State::Enabled:
        return tr("Starts hidden at sign-in through the per-user startup entry.");
    case State::StaleEntry:
        return tr("The startup entry points at a different copy of Kaeru. "
                  "Enable it again to repair the path.");
    case State::DisabledBySystem:
        return tr("Windows has disabled Kaeru in Settings > Apps > Startup. "
                  "Re-enable it there, or choose Repair to clear the block.");
    case State::Disabled:
        break;
    case State::Unavailable:
        break;
    }
    if (!m_lastError.isEmpty())
        return m_lastError;
    return tr("Kaeru does not start with Windows.");
}

} // namespace kaeru
