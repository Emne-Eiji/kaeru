// Kaeru — single authoritative application version.
// The value comes from the CMake project version through KAERU_VERSION; all
// user-facing version surfaces (About, CLI, status JSON, control service)
// must use this helper rather than an independent literal.
#pragma once

#include <QString>

namespace kaeru {

inline QString applicationVersion()
{
    return QStringLiteral(KAERU_VERSION);
}

} // namespace kaeru
