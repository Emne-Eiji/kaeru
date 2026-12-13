// Kaeru — Neon Horizon development placeholder artwork.
// These images are generated entirely in code (simple flat shapes drawn
// with QPainter) as original Kaeru placeholders. They exist so the renderer
// can be developed and tested before final commissioned artwork (with
// documented provenance, see THIRD_PARTY_NOTICES.md) is supplied through
// the renderer's asset directory. No third-party artwork is used here.
#pragma once
#include <QImage>

namespace kaeru::neon {

QImage makeCarPlaceholder();
QImage makePanoramaPlaceholder();
QImage makePalmPlaceholder();
QImage makeLighthousePlaceholder();

} // namespace kaeru::neon
