#include "ScreensaverController.h"
#include "ScreensaverHost.h"

#include "app/Application.h"
#include "platform/PowerMonitor.h"
#include "screensaver/ScreensaverRegistry.h"
#include "screensaver/ScreensaverRenderer.h"

#include <QGuiApplication>
#include <QScreen>
#include <QTimer>

namespace kaeru {

ScreensaverController::ScreensaverController(Application* app, QObject* parent)
    : QObject(parent)
    , m_app(app)
    , m_tick(new QTimer(this))
{
    m_tick->setInterval(16);  // display cadence for animated renderers
    m_tick->setTimerType(Qt::PreciseTimer);
    connect(m_tick, &QTimer::timeout, this, &ScreensaverController::tick);

    connect(qApp, &QGuiApplication::screenAdded, this, &ScreensaverController::onScreenAdded);
    connect(qApp, &QGuiApplication::screenRemoved, this, &ScreensaverController::onScreenRemoved);

    if (m_app && m_app->powerMonitor()) {
        connect(m_app->powerMonitor(), &PowerMonitor::prepareForSleep, this,
                &ScreensaverController::onPrepareForSleep);
    }
}

ScreensaverController::~ScreensaverController()
{
    stop();
}

ScreensaverHost* ScreensaverController::createHost(QScreen* screen)
{
    auto renderer = ScreensaverRegistry::create(m_rendererId);
    if (!renderer || !screen)
        return nullptr;
    auto* host = new ScreensaverHost(this, std::move(renderer));
    host->setScreen(screen);
    host->setGeometry(screen->geometry());
    connect(host, &ScreensaverHost::dismissed, this, [this] { stop(); });
    connect(screen, &QScreen::destroyed, this, [this, screen] { onScreenRemoved(screen); });
    host->startRenderer(m_config, m_assetDir);
    m_hosts.append(host);
    host->showFullScreen();
    host->raise();
    host->activateWindow();
    return host;
}

bool ScreensaverController::start(const QString& rendererId, const QVariantMap& config,
                                  const QString& assetDir)
{
    if (m_running)
        return true;  // already showing; idempotent
    auto probe = ScreensaverRegistry::create(rendererId);
    if (!probe)
        return false;
    m_animated = probe->animated();
    probe.reset();

    m_rendererId = rendererId;
    m_config = config;
    m_assetDir = assetDir;
    m_epoch.start();
    m_running = true;

    for (QScreen* screen : QGuiApplication::screens())
        createHost(screen);

    if (m_hosts.isEmpty() || !m_animated) {
        // Static savers (Black Screen) need no repaint timer.
        if (m_hosts.isEmpty()) {
            m_running = false;
            return false;
        }
    } else {
        m_tick->start();
    }
    emit runningChanged();
    return true;
}

void ScreensaverController::stop()
{
    if (!m_running && m_hosts.isEmpty())
        return;
    m_tick->stop();
    const QList<ScreensaverHost*> hosts = m_hosts;
    m_hosts.clear();
    for (ScreensaverHost* host : hosts) {
        host->close();
        delete host;
    }
    m_running = false;
    emit runningChanged();
}

void ScreensaverController::stopForSuspend()
{
    stop();
}

void ScreensaverController::onPrepareForSleep(bool start)
{
    if (start)
        stopForSuspend();
    // Deliberately no restart on resume: a new explicit Run is required.
}

void ScreensaverController::onScreenAdded(QScreen* screen)
{
    if (m_running)
        createHost(screen);
}

void ScreensaverController::onScreenRemoved(QScreen* screen)
{
    for (int i = m_hosts.size() - 1; i >= 0; --i) {
        if (m_hosts.at(i)->screen() == screen) {
            ScreensaverHost* host = m_hosts.takeAt(i);
            host->close();
            delete host;
        }
    }
}

void ScreensaverController::tick()
{
    for (ScreensaverHost* host : m_hosts)
        host->update();
}

} // namespace kaeru
