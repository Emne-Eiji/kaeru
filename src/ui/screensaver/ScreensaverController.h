// Kaeru — screensaver controller: owns fullscreen hosts and the shared
// run epoch across all displays. Deliberately has NO dependency on
// InhibitionCoordinator: starting or stopping a screensaver can never
// change Keep Awake state. On system suspend the saver stops cleanly
// and is never auto-restarted on resume.
#pragma once
#include <QElapsedTimer>
#include <QObject>
#include <QVariantMap>

class QScreen;
class QTimer;

namespace kaeru {

class Application;
class ScreensaverHost;

class ScreensaverController final : public QObject {
    Q_OBJECT
public:
    explicit ScreensaverController(Application* app, QObject* parent = nullptr);
    ~ScreensaverController() override;

    // Starts the saver on every current display with a shared epoch.
    // Returns false if the renderer id is not allow-listed. Idempotent.
    bool start(const QString& rendererId, const QVariantMap& config,
               const QString& assetDir = QString());
    void stop();  // idempotent; safe to call repeatedly

    bool isRunning() const { return m_running; }
    int hostCount() const { return m_hosts.size(); }
    qint64 elapsedMs() const { return m_running ? m_epoch.elapsed() : 0; }

signals:
    void runningChanged();

public slots:
    void stopForSuspend();

private slots:
    void onScreenAdded(QScreen* screen);
    void onScreenRemoved(QScreen* screen);
    void onPrepareForSleep(bool start);

private:
    ScreensaverHost* createHost(QScreen* screen);
    void tick();

    Application* m_app = nullptr;
    bool m_running = false;
    bool m_animated = true;
    QString m_rendererId;
    QVariantMap m_config;
    QString m_assetDir;
    QElapsedTimer m_epoch;
    QTimer* m_tick = nullptr;
    QList<ScreensaverHost*> m_hosts;
};

} // namespace kaeru
