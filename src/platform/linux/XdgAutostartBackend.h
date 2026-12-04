// Kaeru — XDG autostart backend (spec §7)
// Opt-in, session-scoped, edits ONLY Kaeru's own user autostart entry.
// Never enables systemd lingering; never touches other apps' entries.
#pragma once
#include "platform/AutostartBackend.h"

#include <QString>

namespace kaeru {

class XdgAutostartBackend final : public AutostartBackend {
    Q_OBJECT
public:
    explicit XdgAutostartBackend(QObject* parent = nullptr);

    bool isEnabled() const override;
    bool enable(const QString& extraArgs = QString()) override; // default: --background
    bool disable() override;

    // Diagnostics: path of the entry and whether the desktop dir is usable.
    QString entryPath() const override;
    QString lastError() const override { return m_lastError; }

private:
    QString autostartDir() const;
    QString m_lastError;
};

} // namespace kaeru
