// Kaeru — desktop notification interface (spec §6.3)
// Nonintrusive: standard notifications; no fullscreen interruption; never
// changes system Do Not Disturb. Quiet hours are enforced by callers.
#pragma once
#include <QObject>
#include <QString>

namespace kaeru {

class Notifications : public QObject {
    Q_OBJECT
public:
    explicit Notifications(QObject* parent = nullptr)
        : QObject(parent)
    {
    }
    ~Notifications() override = default;

    virtual bool available() const = 0;
    virtual QString sourceName() const { return QString(); }

    // soundName is a platform hint: an XDG sound name on Linux, ignored (the
    // system notification setting owns sound) on Windows.
    virtual void notify(const QString& title, const QString& body,
                        const QString& iconName = QString(),
                        const QString& soundName = QString()) = 0;

signals:
    // Emitted by adapters that delegate presentation to the tray owner
    // (Windows). Linux delivers through the notification daemon directly.
    void notifyRequested(const QString& title, const QString& body,
                         const QString& soundName);
};

} // namespace kaeru
