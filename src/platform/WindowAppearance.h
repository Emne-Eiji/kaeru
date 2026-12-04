// Kaeru — native window-frame appearance (ADR-007).
// Fusion/QPalette does not colour the Windows title bar; this small helper
// applies the documented DWM immersive-dark attribute when available.
#pragma once

class QWidget;

namespace kaeru {

void applyWindowAppearance(QWidget* window, bool dark);

// Applies the native frame colour to every top-level window as it is shown
// (dialogs and message boxes included). Safe to call more than once.
void installWindowAppearance();

} // namespace kaeru
