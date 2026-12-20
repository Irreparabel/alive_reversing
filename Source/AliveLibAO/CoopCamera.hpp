#pragma once

#include "Map.hpp"
#include "BaseAnimatedWithPhysicsGameObject.hpp"
#include "ScreenManager.hpp"

// COOP: "Im Bild?" in der Simulation ("frei im Abschnitt", Task 8; Fundstellen und Einordnung: docs/KAMERA-ABFRAGEN.md).
// Upstream gibt es nur ein Bild, also meint "im aktuellen Bild" zugleich "hier wird gespielt" und "das Bild, in dem
// das Objekt selbst steht". Im freien Modus (CoopFreeRoam()) gibt es mehrere aktive Zellen, und welche Zelle ein PC
// zeigt, darf die Simulation nicht beeinflussen. Daher zwei Fragen statt einer:
// - Regel: liegt der Punkt im Bild irgendeiner aktiven Zelle (CoopActiveCells, auf beiden PCs gleich)?
// - Relativ zur Zelle des Objekts: liegt der Punkt im Bild der Zelle, in der der Beobachter steht (und ist die aktiv)?
// Ohne freien Modus und im OFF-Build ist jede Funktion hier genau die Originalabfrage der Map.
// Nur in der Simulation aufrufen: beim Zeichnen zeigt die Kamera der Map auf das lokale Bild (CoopViewRenderScope), und
// dort bleiben die Originalabfragen stehen.

namespace AO {

#if NETPLAY_COOP

// COOP: Regel. Wie Map::Is_Point_In_Current_Camera_4449C0, aber im freien Modus "im Bild einer aktiven Zelle".
s16 CoopInActiveCamera(s32 level, s32 path, FP xpos, FP ypos, s16 width);

// COOP: Relativ zur Zelle des Beobachters (obsX/obsY): im freien Modus "im Bild der Zelle, in der der Beobachter steht,
// und diese Zelle ist aktiv". Sonst wie Map::Is_Point_In_Current_Camera_4449C0.
s16 CoopInCameraOf(FP obsX, FP obsY, s32 level, s32 path, FP xpos, FP ypos, s16 width);

// COOP: Regel fuer BaseAnimatedWithPhysicsGameObject::Is_In_Current_Camera_417CC0() == eCamCurrent_0: im freien Modus
// liegt das Begrenzungsrechteck im Bild einer aktiven Zelle (auf dem aktiven Pfad).
bool CoopObjInActiveCamera(BaseAnimatedWithPhysicsGameObject& obj);

// COOP: Relativ zur Zelle des Beobachters fuer Is_In_Current_Camera_417CC0() == eCamCurrent_0: im freien Modus liegt
// das Begrenzungsrechteck des Objekts im Bild der Zelle, in der (obsX, obsY) steht, und diese Zelle ist aktiv.
bool CoopObjInCameraOf(FP obsX, FP obsY, BaseAnimatedWithPhysicsGameObject& obj);

// COOP: Regel fuer Map::Rect_Location_Relative_To_Active_Camera_4448C0(pRect, width) == eCamCurrent_0: im freien Modus
// liegt das Rechteck im Bild einer aktiven Zelle.
bool CoopRectInActiveCamera(PSX_RECT* pRect, s16 width);

// COOP: Relativ zur Zelle des Objekts fuer Bildschirmrechnungen der Simulation (*pScreenManager_4FF7C8->field_10_pCamPos,
// also Map::field_2C_camera_offset): im freien Modus der Kameraursprung der Zelle, in der der Punkt liegt
// (Zelle * Raster + 440/240 wie Map::GoTo_Camera_445050), sonst der Wert der Kamera.
FP_Point CoopCameraOffsetOf(FP xpos, FP ypos);

#else

inline s16 CoopInActiveCamera(s32 level, s32 path, FP xpos, FP ypos, s16 width)
{
    return gMap_507BA8.Is_Point_In_Current_Camera_4449C0(level, path, xpos, ypos, width);
}

inline s16 CoopInCameraOf(FP, FP, s32 level, s32 path, FP xpos, FP ypos, s16 width)
{
    return gMap_507BA8.Is_Point_In_Current_Camera_4449C0(level, path, xpos, ypos, width);
}

inline bool CoopObjInActiveCamera(BaseAnimatedWithPhysicsGameObject& obj)
{
    return obj.Is_In_Current_Camera_417CC0() == CameraPos::eCamCurrent_0;
}

inline bool CoopObjInCameraOf(FP, FP, BaseAnimatedWithPhysicsGameObject& obj)
{
    return obj.Is_In_Current_Camera_417CC0() == CameraPos::eCamCurrent_0;
}

inline bool CoopRectInActiveCamera(PSX_RECT* pRect, s16 width)
{
    return gMap_507BA8.Rect_Location_Relative_To_Active_Camera_4448C0(pRect, width) == CameraPos::eCamCurrent_0;
}

inline FP_Point CoopCameraOffsetOf(FP, FP)
{
    return *pScreenManager_4FF7C8->field_10_pCamPos;
}

#endif

inline s16 CoopInActiveCamera(LevelIds level, s32 path, FP xpos, FP ypos, s16 width)
{
    return CoopInActiveCamera(static_cast<s32>(level), path, xpos, ypos, width);
}

inline s16 CoopInCameraOf(FP obsX, FP obsY, LevelIds level, s32 path, FP xpos, FP ypos, s16 width)
{
    return CoopInCameraOf(obsX, obsY, static_cast<s32>(level), path, xpos, ypos, width);
}

} // namespace AO
