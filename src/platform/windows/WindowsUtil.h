// Kaeru — small Windows helpers shared by the platform adapters.
#pragma once

#include <QString>

#include <windows.h>

namespace kaeru {
namespace win {

inline QString errorMessage(DWORD code)
{
    if (code == 0)
        return QString();
    wchar_t* buffer = nullptr;
    const DWORD len = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM
            | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, code, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        reinterpret_cast<LPWSTR>(&buffer), 0, nullptr);
    QString message;
    if (len && buffer)
        message = QString::fromWCharArray(buffer, static_cast<int>(len)).trimmed();
    if (buffer)
        LocalFree(buffer);
    if (message.isEmpty())
        message = QStringLiteral("Windows error %1").arg(code);
    return message;
}

inline QString lastError()
{
    return errorMessage(GetLastError());
}

inline std::wstring toWide(const QString& value)
{
    return value.toStdWString();
}

} // namespace win
} // namespace kaeru
