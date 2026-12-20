#pragma once

#include "../Types.hpp"

// COOP: Clip-Rechteck eines ScreenClippers auf den Bildschirm begrenzen ("frei im Abschnitt"). Header-only,
// engine-frei, zustandslos. Ein Objekt in einer Zelle neben der Kamera (z. B. ein Vogelportal) rechnet sein Rechteck
// relativ zur Kamera und liegt dann ganz oder teilweise ausserhalb des Bildes; der Software-Renderer uebernimmt es
// ungeprueft und schreibt vor bzw. hinter den Bildspeicher.

// Kanten wie in ScreenClipper::field_30_rect: links/oben inklusive, rechts/unten exklusiv.
struct ClipEdges final
{
    s32 mLeft = 0;
    s32 mTop = 0;
    s32 mRight = 0;
    s32 mBottom = 0;
};

namespace ClipRectDetail {
constexpr s32 Clamp(s32 v, s32 lo, s32 hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}
} // namespace ClipRectDetail

// Ergebnis liegt immer im Bild und ist mindestens 1x1 gross: auch ein ganz ausserhalb liegendes oder verdrehtes
// Rechteck wird nie zu "kein Clipping" (Breite/Hoehe 0 oder negativ), sondern zu einem Pixelstreifen am Rand.
// screenW/screenH > 0.
constexpr ClipEdges ClampClipToScreen(ClipEdges r, s32 screenW, s32 screenH)
{
    ClipEdges out;
    out.mLeft = ClipRectDetail::Clamp(r.mLeft, 0, screenW - 1);
    out.mTop = ClipRectDetail::Clamp(r.mTop, 0, screenH - 1);
    out.mRight = ClipRectDetail::Clamp(r.mRight, out.mLeft + 1, screenW);
    out.mBottom = ClipRectDetail::Clamp(r.mBottom, out.mTop + 1, screenH);
    return out;
}
