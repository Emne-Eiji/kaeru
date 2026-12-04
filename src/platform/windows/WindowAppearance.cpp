#include "platform/WindowAppearance.h"

#include <QApplication>
#include <QEvent>
#include <QPalette>
#include <QWidget>

#include <dwmapi.h>
#include <windows.h>

namespace kaeru {

namespace {

class AppearanceFilter final : public QObject {
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Show) {
            auto* window = qobject_cast<QWidget*>(watched);
            if (window && window->isWindow()) {
                const bool dark =
                    window->palette().color(QPalette::Window).lightness() < 128;
                applyWindowAppearance(window, dark);
            }
        }
        return false;
    }
};

} // namespace

void applyWindowAppearance(QWidget* window, bool dark)
{
    if (!window)
        return;
    const HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (!hwnd)
        return;

    // DWMWA_USE_IMMERSIVE_DARK_MODE = 20 on current Windows 10/11; 19 on the
    // first Windows 10 builds that exposed it. Try both, ignore failures on
    // systems that do not support either (the window stays usable).
    BOOL value = dark ? TRUE : FALSE;
    if (FAILED(DwmSetWindowAttribute(hwnd, 20, &value, sizeof(value))))
        DwmSetWindowAttribute(hwnd, 19, &value, sizeof(value));
}

void installWindowAppearance()
{
    static bool installed = false;
    if (installed || !qApp)
        return;
    qApp->installEventFilter(new AppearanceFilter(qApp));
    installed = true;
}

} // namespace kaeru
