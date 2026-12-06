#include "Application.h"
#include "Paths.h"

#include "platform/AutostartBackend.h"
#include "platform/LockMonitor.h"
#include "platform/Notifications.h"
#include "platform/Platform.h"
#include "platform/PowerMonitor.h"
#include "platform/ThemeWatcher.h"

#include "WorkSessionManager.h"
#include "core/NotifyPolicy.h"
#include "core/Version.h"
#include "storage/Migrations.h"

#include <QCoreApplication>
#include <QDir>
#include <QSettings>
#include <QTime>

#include <cstdio>

namespace kaeru {

Application::~Application() = default;

Application::Application(bool backgroundMode, QObject* parent)
    : QObject(parent)
    , m_background(backgroundMode)
    , m_settings(std::make_unique<Settings>(this))
{
    QDir().mkpath(Paths::configDir());
    QDir().mkpath(Paths::dataDir());
    QDir().mkpath(Paths::cacheDir());

    // 0.3.0: Keep Awake is the sole user-facing feature on Windows and
    // is always available (the GUI no longer exposes module switches). Focus
    // and Work Log are deferred: their core/source/tests and stored data stay
    // intact, but they are not started or recovered in this release.
    m_state.setModuleEnabled(Module::KeepAwake, true);
    m_state.setModuleEnabled(Module::Focus, false);
    m_state.setModuleEnabled(Module::WorkLog, false);

    m_focus = new FocusController(&m_timers, this);
    applyFocusSettingsFromSettings();

    setupBackends();
    setupStorage();

    // Focus controller wiring: keep awake during focus/breaks per settings,
    // notifications on interval completion (policy-gated: notify option +
    // quiet hours; never touches system DND).
    connect(m_focus, &FocusController::intervalStarted, this, [this](FocusController::Phase phase) {
        const bool isBreak = phase == FocusController::Phase::ShortBreak || phase == FocusController::Phase::LongBreak;
        const bool keepAwake = isBreak ? m_settings->focusKeepAwakeDuringBreaks() : m_settings->focusKeepAwakeDuringWork();
        applyFocusKeepAwake(keepAwake, isBreak ? QStringLiteral("Focus break") : QStringLiteral("Focus session"));
    });
    connect(m_focus, &FocusController::stoppedIdle, this, [this] { applyFocusKeepAwake(false, QString()); });
    connect(m_focus, &FocusController::intervalCompleted, this,
        [this](FocusController::Phase phase, qint64 planned, qint64 achieved) {
            // Optional link (spec §6.4): record completed work intervals into
            // focus_sessions (never into work-log segments — no double
            // counting) when the user enabled recording.
            if (phase == FocusController::Phase::Work && m_work
                && m_state.isModuleEnabled(Module::Focus)
                && m_state.isModuleEnabled(Module::WorkLog)
                && m_settings->focusRecordInWorkLog())
                m_work->recordFocusWork(planned, achieved, nullptr);
            emit focusIntervalFinished(phase);
        });

    // Focus interval notifications (WP-04): plain desktop notification with
    // optional XDG sound name; suppressed by the notify option / quiet hours.
    connect(this, &Application::focusIntervalFinished, this, [this](FocusController::Phase phase) {
        if (!m_notifications || !m_notifications->available())
            return;
        const bool notifyEnabled = m_settings->notificationsEnabled()
            && m_focus->options().notifyOnInterval;
        const bool quietActive = m_focus->quietHoursActive();
        const NotifyDecision decision = decideFocusIntervalNotification(notifyEnabled, quietActive);
        if (qEnvironmentVariableIsSet("KAERU_DEBUG_SETTINGS"))
            std::fprintf(stderr, "[kaeru] notify decision: want=%d quiet=%d → notify=%d (%s)\n",
                         notifyEnabled ? 1 : 0, quietActive ? 1 : 0,
                         decision.notify ? 1 : 0, qPrintable(decision.reason));
        if (!decision.notify)
            return;
        const QString sound = m_settings->soundEnabled() ? QStringLiteral("complete") : QString();
        if (phase == FocusController::Phase::Work
            && m_focus->mode() == FocusController::Mode::Custom) {
            m_notifications->notify(tr("Focus countdown complete"),
                tr("Your focus countdown has finished."), QString(), sound);
        } else if (phase == FocusController::Phase::Work) {
            const bool longBreak = m_focus->completedWorkIntervals() > 0
                && m_focus->completedWorkIntervals() % (m_focus->options().longBreakEvery <= 0
                                                            ? 4 : m_focus->options().longBreakEvery) == 0;
            m_notifications->notify(tr("Focus interval complete"),
                longBreak ? tr("Time for a long break.") : tr("Time for a short break."),
                QString(), sound);
        } else {
            m_notifications->notify(tr("Break over"),
                m_focus->options().autoNext
                    ? tr("The next focus interval has started.")
                    : tr("Ready for the next focus interval."),
                QString(), sound);
        }
    });

    // Timed keep-awake expiry notification (user setting).
    connect(this, &Application::keepAwakeExpired, this, [this](const QString& reason) {
        if (!m_notifications || !m_notifications->available())
            return;
        const NotifyDecision decision =
            decideKeepAwakeExpiryNotification(m_settings->notificationsEnabled()
                                              && m_settings->keepAwakeNotifications());
        if (!decision.notify)
            return;
        const QString sound = m_settings->soundEnabled() ? QStringLiteral("complete") : QString();
        m_notifications->notify(tr("Keep awake ended"), reason, QString(), sound);
    });

    // Platform monitors
    if (m_powerMonitor) {
        connect(m_powerMonitor.get(), &PowerMonitor::prepareForSleep, this, &Application::onPrepareForSleep);
        const QString monitorDetail = m_powerMonitor->detail();
        m_capabilities.update(QStringLiteral("suspend-events"), {
            QStringLiteral("suspend-events"), QStringLiteral("Suspend/resume events"),
            m_powerMonitor->availabilityStatus(),
            m_powerMonitor->sourceName(), m_powerMonitor->available()
                ? (monitorDetail.isEmpty()
                       ? QStringLiteral("suspend/resume boundary observed")
                       : monitorDetail)
                : QStringLiteral("no suspend signal source found — suspend boundary not detected") });
    }
    if (m_lockMonitor) {
        connect(m_lockMonitor.get(), &LockMonitor::lockStateChanged, this, &Application::onLockChanged);
        m_capabilities.update(QStringLiteral("screen-lock-detection"), {
            QStringLiteral("screen-lock-detection"), QStringLiteral("Screen lock detection"),
            m_lockMonitor->available() ? QStringLiteral("available") : QStringLiteral("unavailable"),
            m_lockMonitor->available() ? m_lockMonitor->sourceName() : QString(),
            m_lockMonitor->available() ? QStringLiteral("lock events observed")
                                       : QStringLiteral("no lock signal source found") });
    }
    if (m_notifications) {
        m_capabilities.update(QStringLiteral("notifications"), {
            QStringLiteral("notifications"), QStringLiteral("Desktop notifications"),
            m_notifications->available() ? QStringLiteral("available") : QStringLiteral("unavailable"),
            m_notifications->sourceName(),
            m_notifications->available() ? QStringLiteral("ready") : QStringLiteral("notification service not found") });
    }
    m_capabilities.update(QStringLiteral("idle-detection"), {
        QStringLiteral("idle-detection"), QStringLiteral("Idle detection (input activity)"),
        QStringLiteral("unavailable"), QString(),
        QStringLiteral("not part of this release; Keep Awake does not require it") });

    // Timer completions are consumed by FocusController. Keep Awake expiry is
    // driven by the coordinator registry (wall-clock deadline), which emits
    // the request payload once and refuses to stack stale timers.
    connect(&m_inhibition, &InhibitionCoordinator::expired,
        this, &Application::onKeepAwakeExpired);

    startTickTimer();
}

void Application::setupStorage()
{
    // Work Log is deferred in 0.3.0: do not open, migrate or otherwise touch
    // the preserved database. Diagnostics reports this honestly and the
    // feature can be re-enabled in a later release without data loss.
    if (!m_state.isModuleEnabled(Module::WorkLog)) {
        m_storageReady = false;
        m_capabilities.update(QStringLiteral("work-log-storage"), {
            QStringLiteral("work-log-storage"), QStringLiteral("Work Log storage (SQLite)"),
            QStringLiteral("deferred"), QString(),
            tr("Work Log is deferred in this release; existing data is not opened or modified") });
        return;
    }

    m_db = std::make_unique<Database>();
    QString err;
    if (!m_db->open(&err) || !Migrations::apply(m_db->handle(), &err)) {
        m_storageReady = false;
        m_capabilities.update(QStringLiteral("work-log-storage"), {
            QStringLiteral("work-log-storage"), QStringLiteral("Work Log storage (SQLite)"),
            QStringLiteral("failed"), QString(),
            tr("Cannot open the work-log database: %1").arg(err) });
        return;
    }
    m_storageReady = true;
    m_projects = std::make_unique<ProjectRepository>(m_db->handle());
    m_sessions = std::make_unique<SessionRepository>(m_db->handle());
    m_work = std::make_unique<WorkSessionManager>(m_sessions.get(), m_projects.get(), this);
    m_work->setSettings(m_settings.get());

    // Conservative recovery of interrupted sessions, only while the deferred
    // Work Log module is explicitly active (never touch history otherwise).
    if (m_state.isModuleEnabled(Module::WorkLog)) {
        const WorkSessionManager::RecoveryOutcome recovery = m_work->recoverInterrupted();
        for (const QString& note : recovery.notes)
            m_recoveryNotes << note;
    }

    m_capabilities.update(QStringLiteral("work-log-storage"), {
        QStringLiteral("work-log-storage"), QStringLiteral("Work Log storage (SQLite)"),
        QStringLiteral("available"), QStringLiteral("QSQLITE + WAL"),
        tr("Database at %1; versioned migrations applied")
            .arg(m_db->filePath()) });
}

void Application::setupBackends()
{
    // The factory selects the concrete platform adapters at configure time;
    // this file contains no platform #ifdefs and no platform types.
    PlatformServices services = createPlatformServices(this);
    m_backends = std::move(services.inhibitionBackends);
    m_powerMonitor = std::move(services.powerMonitor);
    m_lockMonitor = std::move(services.lockMonitor);
    m_notifications = std::move(services.notifications);
    m_autostart = std::move(services.autostart);
    m_themeWatcher = std::move(services.themeWatcher);

    for (int i = 0; i < static_cast<int>(m_backends.size()); ++i)
        m_inhibition.addBackend(m_backends[static_cast<size_t>(i)].get(), i);
    m_inhibition.setAppState(&m_state);

    // Capability registry: report which backend actually covers each
    // capability, in preference order, with its own honest detail text.
    QString sleepSource;
    QString sleepDetail;
    QString idleSource;
    QString idleDetail;
    for (const auto& backend : m_backends) {
        const Capabilities caps = backend->supportedCapabilities();
        if (sleepSource.isEmpty() && caps.testFlag(Capability::SystemSleep)) {
            sleepSource = backend->backendId();
            sleepDetail = backend->availabilityDetail();
        }
        if (idleSource.isEmpty() && caps.testFlag(Capability::SessionIdle)) {
            idleSource = backend->backendId();
            idleDetail = backend->availabilityDetail();
        }
    }
    m_capabilities.update(QStringLiteral("system-sleep-inhibition"), {
        QStringLiteral("system-sleep-inhibition"), QStringLiteral("Prevent automatic system sleep"),
        sleepSource.isEmpty() ? QStringLiteral("unavailable") : QStringLiteral("available"),
        sleepSource,
        sleepSource.isEmpty() ? QStringLiteral("no backend available") : sleepDetail });
    m_capabilities.update(QStringLiteral("session-idle-inhibition"), {
        QStringLiteral("session-idle-inhibition"), QStringLiteral("Keep display awake (idle inhibition)"),
        idleSource.isEmpty() ? QStringLiteral("unavailable") : QStringLiteral("available"),
        idleSource,
        idleSource.isEmpty()
            ? QStringLiteral("no backend can keep a display awake — not claimed")
            : idleDetail });
}

void Application::startTickTimer()
{
    m_tickTimer.setInterval(1000);
    connect(&m_tickTimer, &QTimer::timeout, this, &Application::onTick);
    m_tickTimer.start();
}

void Application::onTick()
{
    const QDateTime now = QDateTime::currentDateTimeUtc();
    m_timers.tick();
    m_inhibition.tick(now);
    // Work Log is deferred in this release: never checkpoint or otherwise
    // mutate a session that may still exist in the preserved database.
    if (m_work && m_state.isModuleEnabled(Module::WorkLog))
        m_work->tick(); // 60 s recovery checkpoints while recording
}

void Application::onKeepAwakeExpired(const QUuid& requestId, const InhibitionRequest& request)
{
    Q_UNUSED(request)
    if (!m_manualAwake.isActive() || m_manualAwake.requestId() != requestId)
        return;
    m_manualAwake.stop();
    emit keepAwakeExpired(tr("Your Keep Awake time has ended. The computer may sleep again."));
}

void Application::onPrepareForSleep(bool start)
{
    m_timers.onPrepareForSleep(start);
    if (m_work && m_state.isModuleEnabled(Module::WorkLog))
        m_work->onSuspendBoundary(start);
    if (start) {
        // Explicitly requested awake sessions keep their logical identity
        // across suspend. Windows ends the OS power request during sleep, so
        // the backend re-creates its handles on resume; the request itself is
        // not force-released here.
    } else {
        // Re-acquire platform holds that the OS dropped across suspend, then
        // reevaluate awake deadlines against the wall clock.
        m_inhibition.notifyResume();
        m_inhibition.tick(QDateTime::currentDateTimeUtc());
    }
}

void Application::onLockChanged(bool locked)
{
    if (m_work && m_state.isModuleEnabled(Module::WorkLog))
        m_work->onLockChanged(locked);
}

QUuid Application::beginManualAwake(const InhibitionRequest& request)
{
    if (!m_state.isModuleEnabled(Module::KeepAwake))
        return QUuid();
    // A new explicit request is itself the user's resume action: clear any
    // previous "turned off" suppression before starting.
    if (m_inhibition.suppressed())
        m_inhibition.resumeAutomatic();

    // Single manual session: add the replacement first (the binding can stay
    // covered), then drop the previous request. This prevents a release /
    // re-acquire gap and guarantees the newest duration wins.
    const QUuid previous = m_manualAwake.requestId();
    const QUuid id = m_manualAwake.start(request);
    if (id.isNull())
        return QUuid();
    m_inhibition.addRequest(m_manualAwake.request());
    if (!previous.isNull())
        m_inhibition.removeRequest(previous);
    return id;
}

void Application::awakeOn(qint64 durationMs, const QString& mode)
{
    if (durationMs <= 0) {
        awakeIndefinite(QString());
        return;
    }
    beginManualAwake(ManualAwakeSession::timedRequest(durationMs, mode));
}

void Application::awakeOff()
{
    // "Turn off Keep Awake now": stop protection immediately and suppress
    // automatic reactivation until the user starts a new request (spec §6.2).
    m_manualAwake.stop();
    m_inhibition.suppressAll(QStringLiteral("turned off manually; choose a duration to start again"));
}

void Application::awakeIndefinite(const QString& reason)
{
    beginManualAwake(ManualAwakeSession::indefiniteRequest(QStringLiteral("both"), reason));
}

void Application::awakeUntil(const QDateTime& localUntil, const QString& reason)
{
    if (!localUntil.isValid())
        return;
    beginManualAwake(ManualAwakeSession::untilRequest(localUntil.toUTC(),
        QStringLiteral("both"), reason));
}

AwakeDuration Application::lastAwakeDuration() const
{
    AwakeDuration d;
    if (!AwakeDuration::fromToken(m_settings->lastAwakeDurationToken(), &d))
        return AwakeDuration::standard(AwakeDuration::Kind::Hour1);
    return d;
}

void Application::selectAwakeDuration(const AwakeDuration& duration)
{
    // Reject an invalid custom value rather than silently substituting a
    // different duration. The dialog/UI validates first; this guard keeps
    // every caller (including future ones) honest.
    if (duration.isCustom()) {
        if (duration.customMs < kMinCustomAwakeMs
            || duration.customMs > kMaxCustomAwakeMs
            || duration.customMs % (60LL * 1000) != 0)
            return;
    } else if (!duration.isIndefinite() && duration.durationMs() <= 0) {
        return;
    }

    m_settings->setLastAwakeDurationToken(duration.token());
    if (duration.isIndefinite())
        awakeIndefinite(QString());
    else
        awakeOn(duration.durationMs(), QStringLiteral("both"));
}

void Application::activateLastAwakeDuration()
{
    // awakeOn()/awakeIndefinite() create a fresh request timestamp, so a new
    // activation never resumes an expired or previously stopped timer.
    selectAwakeDuration(lastAwakeDuration());
}

void Application::toggleKeepAwake()
{
    const EffectiveStatus status = awakeState().status;
    if (status == EffectiveStatus::Active || status == EffectiveStatus::PartiallyActive) {
        awakeOff();
        return;
    }
    if (status == EffectiveStatus::Activating)
        return; // one request at a time; do not stack a duplicate activation
    activateLastAwakeDuration();
}

bool Application::keepAwakeConfirmedActive() const
{
    const EffectiveStatus status = awakeState().status;
    return status == EffectiveStatus::Active || status == EffectiveStatus::PartiallyActive;
}

void Application::releaseKeepAwake(const QUuid& requestId)
{
    if (m_manualAwake.isActive() && m_manualAwake.requestId() == requestId)
        m_manualAwake.stop();
    m_inhibition.removeRequest(requestId);
}

void Application::resumeAutomaticRules()
{
    m_inhibition.resumeAutomatic();
}

void Application::pauseAll()
{
    m_state.setPausedAll(true);
    m_manualAwake.stop();
    if (m_focus)
        m_focus->stop();
    m_inhibition.releaseAll();
    // Work Log pause is wired in WP-05.
}

void Application::unpauseAll()
{
    m_state.setPausedAll(false);
    // Returns to safe inactive state; interrupted manual sessions are not
    // restarted automatically (spec §7) — user starts them explicitly.
}

void Application::applyFocusKeepAwake(bool active, const QString& reason)
{
    static QUuid focusRequestId;
    if (active) {
        InhibitionRequest r;
        r.source = RequestSource::Focus;
        r.reason = reason;
        r.priority = 20;
        r.expiration = ExpirationPolicy::None;
        r.capabilities = Capability::SystemSleep | Capability::SessionIdle;
        focusRequestId = m_inhibition.addRequest(r);
    } else if (!focusRequestId.isNull()) {
        m_inhibition.removeRequest(focusRequestId);
        focusRequestId = QUuid();
    }
}

void Application::applyFocusSettingsFromSettings()
{
    // Seed the controller from persisted preferences (quiet hours included;
    // the UI page preserves quiet fields when it re-applies its widgets).
    FocusController::Options o;
    o.workMs = m_settings->focusWorkMinutes() * 60LL * 1000;
    o.shortBreakMs = m_settings->focusShortBreakMinutes() * 60LL * 1000;
    o.longBreakMs = m_settings->focusLongBreakMinutes() * 60LL * 1000;
    o.longBreakEvery = m_settings->focusLongBreakEvery();
    o.autoNext = m_settings->focusAutoNext();
    o.keepAwakeDuringWork = m_settings->focusKeepAwakeDuringWork();
    o.keepAwakeDuringBreaks = m_settings->focusKeepAwakeDuringBreaks();
    o.recordInWorkLog = m_settings->focusRecordInWorkLog();
    o.notifyOnInterval = m_settings->notificationsEnabled();
    o.soundOnNotify = m_settings->soundEnabled();
    o.quietHoursEnabled = m_settings->quietHoursEnabled();
    const QTime from = QTime::fromString(m_settings->quietFrom(), QStringLiteral("HH:mm"));
    const QTime to = QTime::fromString(m_settings->quietTo(), QStringLiteral("HH:mm"));
    o.quietFromMinutes = from.isValid() ? from.hour() * 60 + from.minute() : 0;
    o.quietToMinutes = to.isValid() ? to.hour() * 60 + to.minute() : 0;
    if (qEnvironmentVariableIsSet("KAERU_DEBUG_SETTINGS"))
        std::fprintf(stderr, "[kaeru] focus options: quiet=%d from=%d to=%d\n",
                     o.quietHoursEnabled ? 1 : 0, o.quietFromMinutes, o.quietToMinutes);
    if (m_focus)
        m_focus->setOptions(o);
}

void Application::prepareQuit()
{
    // Quit stops recording (close segment + session — graceful shutdown, so
    // no recovery is needed on next start) and releases every owned inhibitor.
    // While Work Log is deferred, leave any preserved session untouched.
    m_manualAwake.stop();
    if (m_work && m_state.isModuleEnabled(Module::WorkLog))
        m_work->stop(nullptr);
    if (m_focus)
        m_focus->stop();
    m_inhibition.releaseAll();
    m_state.setPausedAll(false);
    m_tickTimer.stop();
    m_settings->sync();
}

EffectiveAwakeState Application::awakeState() const
{
    return m_inhibition.effectiveState(QDateTime::currentDateTimeUtc());
}

QVariantMap Application::statusJson() const
{
    QVariantMap m;
    m[QStringLiteral("app")] = QStringLiteral("kaeru");
    m[QStringLiteral("version")] = applicationVersion();
    m[QStringLiteral("modules")] = m_state.toJson();
    m[QStringLiteral("keepAwake")] = awakeState().toJson();

    QVariantMap focus;
    focus[QStringLiteral("phase")] = m_focus ? m_focus->phaseLabel() : QStringLiteral("idle");
    focus[QStringLiteral("remainingMs")] = m_focus ? m_focus->remainingMs() : qint64(-1);
    m[QStringLiteral("focus")] = focus;

    QVariantMap work;
    if (m_work && m_work->isActive()) {
        const SessionRecord s = m_work->session();
        work[QStringLiteral("active")] = true;
        work[QStringLiteral("startedAt")] = s.startedUtc.toString(Qt::ISODate);
        work[QStringLiteral("todayWorkMs")] = m_work->todayWorkMs();
    } else {
        work[QStringLiteral("active")] = false;
        work[QStringLiteral("todayWorkMs")] = m_work ? m_work->todayWorkMs() : qint64(0);
    }
    work[QStringLiteral("recoveryNotes")] = QVariant(m_recoveryNotes);
    m[QStringLiteral("workLog")] = work;

    m[QStringLiteral("background")] = m_background;
    return m;
}

QVariantMap Application::diagnosticsJson() const
{
    QVariantMap m;
    m[QStringLiteral("version")] = applicationVersion();
    m[QStringLiteral("capabilities")] = m_capabilities.toJson();
    m[QStringLiteral("keepAwake")] = awakeState().toJson();

    QVariantList bindings;
    for (const InhibitionBinding& b : m_inhibition.bindings()) {
        bindings.append(QVariantMap {
            { QStringLiteral("id"), b.id },
            { QStringLiteral("backend"), b.backendId },
            { QStringLiteral("state"), bindingStateName(b.state) },
            { QStringLiteral("error"), b.errorDetail },
        });
    }
    m[QStringLiteral("bindings")] = bindings;
    return m;
}

} // namespace kaeru
