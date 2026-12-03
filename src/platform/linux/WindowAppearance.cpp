#include "platform/WindowAppearance.h"

namespace kaeru {

void applyWindowAppearance(QWidget* window, bool dark)
{
    Q_UNUSED(window)
    Q_UNUSED(dark)
    // Linux window managers own their decorations; nothing to apply.
}

void installWindowAppearance()
{
    // Nothing to install; the window manager owns frame colours.
}

} // namespace kaeru
