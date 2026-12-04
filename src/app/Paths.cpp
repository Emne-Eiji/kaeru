#include "Paths.h"

#include <QDir>
#include <QStandardPaths>

namespace kaeru {

namespace {

// The test sandbox always wins: tests and integration scripts must never
// touch the user's real profile.
QString testHome()
{
    return qEnvironmentVariable("KAERU_TEST_HOME");
}

#ifndef Q_OS_WIN
QString xdgBase(const char* envVar, QStandardPaths::StandardLocation fallback)
{
    const QString sandbox = testHome();
    if (!sandbox.isEmpty())
        return sandbox;
    const QString env = qEnvironmentVariable(envVar);
    if (!env.isEmpty())
        return env;
    return QStandardPaths::writableLocation(fallback);
}
#endif

#ifdef Q_OS_WIN
QString roamingBase()
{
    const QString sandbox = testHome();
    if (!sandbox.isEmpty())
        return sandbox;
    const QString env = qEnvironmentVariable("APPDATA");
    if (!env.isEmpty())
        return env;
    return QDir::homePath() + QStringLiteral("/AppData/Roaming");
}

QString localBase()
{
    const QString sandbox = testHome();
    if (!sandbox.isEmpty())
        return sandbox;
    const QString env = qEnvironmentVariable("LOCALAPPDATA");
    if (!env.isEmpty())
        return env;
    return QDir::homePath() + QStringLiteral("/AppData/Local");
}
#endif

} // namespace

QString Paths::configHome()
{
#ifdef Q_OS_WIN
    return roamingBase();
#else
    return xdgBase("XDG_CONFIG_HOME", QStandardPaths::GenericConfigLocation);
#endif
}

QString Paths::dataHome()
{
#ifdef Q_OS_WIN
    return localBase();
#else
    return xdgBase("XDG_DATA_HOME", QStandardPaths::GenericDataLocation);
#endif
}

QString Paths::cacheHome()
{
#ifdef Q_OS_WIN
    return localBase();
#else
    return xdgBase("XDG_CACHE_HOME", QStandardPaths::GenericCacheLocation);
#endif
}

QString Paths::runtimeDir()
{
    const QString sandbox = testHome();
    if (!sandbox.isEmpty())
        return sandbox + QStringLiteral("/runtime");
#ifdef Q_OS_WIN
    // No runtime directory: Windows IPC uses a named pipe. Kept for the
    // shared interface and diagnostics only.
    return dataDir() + QStringLiteral("/runtime");
#else
    const QString env = qEnvironmentVariable("XDG_RUNTIME_DIR");
    return env.isEmpty() ? dataHome() : env;
#endif
}

QString Paths::configDir()
{
#ifdef Q_OS_WIN
    return configHome() + QStringLiteral("/Kaeru");
#else
    return configHome() + QStringLiteral("/kaeru");
#endif
}

QString Paths::dataDir()
{
#ifdef Q_OS_WIN
    return dataHome() + QStringLiteral("/Kaeru");
#else
    return dataHome() + QStringLiteral("/kaeru");
#endif
}

QString Paths::cacheDir()
{
#ifdef Q_OS_WIN
    return cacheHome() + QStringLiteral("/Kaeru/cache");
#else
    return cacheHome() + QStringLiteral("/kaeru");
#endif
}

QString Paths::settingsFile()
{
#ifdef Q_OS_WIN
    return configDir() + QStringLiteral("/kaeru.ini");
#else
    return configDir() + QStringLiteral("/kaeru.conf");
#endif
}

QString Paths::databaseFile() { return dataDir() + QStringLiteral("/kaeru.db"); }

void Paths::applyTestSandbox(const QString& testHomeRoot)
{
    qputenv("KAERU_TEST_HOME", testHomeRoot.toUtf8());
    qputenv("XDG_CONFIG_HOME", (testHomeRoot + QStringLiteral("/config")).toUtf8());
    qputenv("XDG_DATA_HOME", (testHomeRoot + QStringLiteral("/data")).toUtf8());
    qputenv("XDG_CACHE_HOME", (testHomeRoot + QStringLiteral("/cache")).toUtf8());
}

} // namespace kaeru
