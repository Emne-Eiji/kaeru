// Kaeru — platform-neutral suspend/resume monitor (spec §6.6, ADR-003)
// Implementations report the suspend boundary honestly: available() is only
// true when the OS actually delivers the relevant signal.
#pragma once
#include <QObject>
#include <QString>

namespace kaeru {

class PowerMonitor : public QObject {
    Q_OBJECT
public:
    explicit PowerMonitor(QObject* parent = nullptr)
        : QObject(parent)
    {
    }
    ~PowerMonitor() override = default;

    virtual bool available() const = 0;
    virtual bool preparingForSleep() const = 0;
    virtual QString sourceName() const { return QString(); }

signals:
    // start=true: system is about to suspend; start=false: resumed.
    void prepareForSleep(bool start);
};

} // namespace kaeru
