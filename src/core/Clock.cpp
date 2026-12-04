#include "Clock.h"

#include <QElapsedTimer>

#ifdef Q_OS_LINUX
#include <time.h>
#endif
#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace kaeru {

class MonotonicTimeSource::Impl {
public:
    QElapsedTimer timer;
};

MonotonicTimeSource::MonotonicTimeSource() : d(new Impl)
{
    d->timer.start();
}

qint64 MonotonicTimeSource::nowMs() const
{
    return d->timer.elapsed();
}

class BootTimeSource::Impl {
public:
    bool ok = false;
    QElapsedTimer fallback; // used only if CLOCK_BOOTTIME unavailable
#ifdef Q_OS_LINUX
    struct timespec origin {};
#endif
#ifdef Q_OS_WIN
    // QueryInterruptTime includes suspend/hibernation and is the documented
    // Windows equivalent of CLOCK_BOOTTIME (available since Windows 10 1607).
    // Resolved dynamically: MinGW's import library does not export it.
    using QueryInterruptTimeFn = void(WINAPI*)(PULONGLONG);
    QueryInterruptTimeFn queryInterrupt = nullptr;
    ULONGLONG origin = 0;
#endif
};

BootTimeSource::BootTimeSource() : d(new Impl)
{
    d->fallback.start();
#ifdef Q_OS_LINUX
    struct timespec ts;
    if (clock_gettime(CLOCK_BOOTTIME, &ts) == 0) {
        d->origin = ts;
        d->ok = true;
    }
#endif
#ifdef Q_OS_WIN
    d->queryInterrupt = reinterpret_cast<Impl::QueryInterruptTimeFn>(
        GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "QueryInterruptTime"));
    if (d->queryInterrupt) {
        d->queryInterrupt(&d->origin);
        d->ok = true;
    } else {
        // GetTickCount64 is also interrupt-time based (includes sleep) and is
        // available since Vista; it is an honest fallback, not a fake.
        d->origin = GetTickCount64() * 10000ULL;
        d->ok = true;
    }
#endif
}

qint64 BootTimeSource::nowMs() const
{
#ifdef Q_OS_LINUX
    if (d->ok) {
        struct timespec ts;
        if (clock_gettime(CLOCK_BOOTTIME, &ts) == 0) {
            qint64 sec = static_cast<qint64>(ts.tv_sec) - static_cast<qint64>(d->origin.tv_sec);
            qint64 nsec = static_cast<qint64>(ts.tv_nsec) - static_cast<qint64>(d->origin.tv_nsec);
            if (nsec < 0) { nsec += 1000000000LL; sec -= 1; }
            return sec * 1000 + nsec / 1000000;
        }
    }
#endif
#ifdef Q_OS_WIN
    if (d->ok) {
        ULONGLONG now = 0;
        if (d->queryInterrupt)
            d->queryInterrupt(&now);
        else
            now = GetTickCount64() * 10000ULL;
        return static_cast<qint64>((now - d->origin) / 10000ULL);
    }
#endif
    // Honest fallback: behave as monotonic (countdown will pause across
    // suspend). Callers must check BootTimeSource::available() and report
    // the limitation (ADR-003); we never silently pretend.
    return d->fallback.elapsed();
}

bool BootTimeSource::available()
{
#ifdef Q_OS_LINUX
    struct timespec ts;
    return clock_gettime(CLOCK_BOOTTIME, &ts) == 0;
#elif defined(Q_OS_WIN)
    // QueryInterruptTime (Win10 1607+) or the GetTickCount64 fallback.
    return true;
#else
    return false;
#endif
}

WallTimeSource::WallTimeSource(const QString& timeZoneId)
{
    if (timeZoneId.isEmpty())
        m_tz = QTimeZone::systemTimeZone();
    else
        m_tz = QTimeZone(timeZoneId.toUtf8());
    if (!m_tz.isValid())
        m_tz = QTimeZone::utc();
}

qint64 WallTimeSource::nowMs() const
{
    return QDateTime::currentMSecsSinceEpoch();
}

QDateTime WallTimeSource::nowUtc() const
{
    return QDateTime::currentDateTimeUtc();
}

QDateTime WallTimeSource::nowLocal() const
{
    return QDateTime::currentDateTime().toTimeZone(m_tz);
}

} // namespace kaeru
