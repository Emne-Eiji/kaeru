// Kaeru — screen-lock observation interface (spec §6.6)
// Platform adapters report lock state; none may unlock or circumvent a lock.
#pragma once
#include <QObject>
#include <QString>

namespace kaeru {

class LockMonitor : public QObject {
    Q_OBJECT
public:
    explicit LockMonitor(QObject* parent = nullptr)
        : QObject(parent)
    {
    }
    ~LockMonitor() override = default;

    virtual bool available() const = 0;
    virtual QString sourceName() const = 0;
    virtual bool isLocked() const = 0;

signals:
    void lockStateChanged(bool locked);
};

} // namespace kaeru
