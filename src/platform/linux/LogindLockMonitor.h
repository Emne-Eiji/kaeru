// Kaeru — screen lock monitor (spec §6.6)
// Sources: org.gnome.ScreenSaver ActiveChanged (GNOME) + logind LockedHint.
// Never unlocks; only observes (privacy: no lock circumvention).
#pragma once
#include "platform/LockMonitor.h"

namespace kaeru {

class LogindLockMonitor final : public LockMonitor {
    Q_OBJECT
public:
    explicit LogindLockMonitor(QObject* parent = nullptr);

    bool available() const override { return m_available; }
    QString sourceName() const override { return m_source; }
    bool isLocked() const override { return m_locked; }

private slots:
    void onGnomeActiveChanged(bool active);
    void onPropertiesChanged(const QString& interface, const QVariantMap& changed, const QStringList& invalidated);

private:
    bool m_available = false;
    bool m_locked = false;
    QString m_source;
};

} // namespace kaeru
