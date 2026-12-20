#pragma once

#include "../Types.hpp"
#include "ActiveCells.hpp"
#include "CameraCell.hpp"

// COOP: Zu welcher Kamerazelle gehoert ein Spielobjekt ("frei im Abschnitt")? Header-only, engine-frei.

// Wert von BaseGameObject::field_E_padding, solange das Objekt fuer keine Zelle gebaut wurde.
constexpr s16 kNoHomeCell = -1;

// Bauzelle gepackt wie der Kamera-Index des Pfades (x + y * max_cams_x).
constexpr s16 PackHomeCell(s32 camX, s32 camY, s32 maxCamsX)
{
    return static_cast<s16>(camX + camY * maxCamsX);
}

// {kNoCameraCell, 0} = keiner Zelle zugeordnet (auch ohne Pfaddaten, maxCamsX <= 0).
constexpr CameraCell UnpackHomeCell(s16 packed, s32 maxCamsX)
{
    if (packed < 0 || maxCamsX <= 0)
    {
        return CameraCell{kNoCameraCell, 0};
    }
    return CameraCell{packed % maxCamsX, packed / maxCamsX};
}

// Objekte mit Weltposition zaehlen nach ihrer aktuellen Position (sie wandern), Objekte ohne Position nach der
// Zelle, fuer die sie gebaut wurden. homeCell ist {kNoCameraCell, 0}, wenn es keine gibt.
constexpr CameraCell ObjectCell(bool hasPosition, CameraCell positionCell, CameraCell homeCell)
{
    return hasPosition ? positionCell : homeCell;
}

// COOP: Ueberspringt ein Objekt beim Bildwechsel VScreenChanged? Nur bei gleichem Level und Pfad (Bauzellen tragen
// keinen Pfad), mit einer Zelle, und nur, wenn diese Zelle nach dem Wechsel aktiv ist. Alles andere bekommt
// VScreenChanged wie im Original.
inline bool KeepsOnScreenChange(bool samePath, CameraCell obj, const ActiveCells& after)
{
    return samePath && obj.mX != kNoCameraCell && obj.mY != kNoCameraCell && after.Contains(obj);
}
