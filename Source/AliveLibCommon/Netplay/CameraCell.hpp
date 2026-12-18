#pragma once

#include "../Types.hpp"

// COOP: Kamerazelle (Rasterfeld eines Pfades) einer Weltposition. Header-only, engine-frei, zustandslos.
// Upstream steht der gesteuerte Held immer in der aktuellen Kamerazelle oder tritt gerade aus ihr heraus; alles,
// was an die geladene Kamera gebunden ist (TLV-Ressourcen wie ABESTONE.BAN, Kamerawechsel), verlaesst sich darauf.
// Im Coop kann ein Held beliebig weit weg von der Kamera stehen, daher pruefen die Aufrufer seine Zelle.
struct CameraCell final
{
    s32 mX = 0;
    s32 mY = 0;
};

// Abrunden statt Abschneiden: ein Held links vom oder ueber dem Pfad (negative Koordinate) liegt in Zelle -1.
constexpr s32 CameraCellFloorDiv(s32 value, s32 cellSize)
{
    return value >= 0 ? value / cellSize : -((-value + cellSize - 1) / cellSize);
}

// x und y sind ganze Weltkoordinaten (FP_GetExponent), gridWidth/gridHeight die Rastergroesse aus den Pfaddaten.
constexpr CameraCell CameraCellOf(s32 x, s32 y, s32 gridWidth, s32 gridHeight)
{
    return CameraCell{CameraCellFloorDiv(x, gridWidth), CameraCellFloorDiv(y, gridHeight)};
}

constexpr bool SameCameraCell(CameraCell a, CameraCell b)
{
    return a.mX == b.mX && a.mY == b.mY;
}

// Darf ein Held einen Kamerawechsel um einen Schritt (dx, dy) ausloesen (BaseAliveGameObject::
// SetActiveCameraDelayedFromDir_401C90)? Nur aus der aktuellen Kamerazelle oder aus der Zielzelle dieses Schritts.
// Upstream steht der Ausloeser dort immer; Is_In_Current_Camera_417CC0 sagt nur "oben/unten/links/rechts", egal wie
// weit weg, und der Wechsel versetzt den Ausloeser an den Rand der Zielzelle (VSetXSpawn/VSetYSpawn) - ein Held zwei
// Zeilen ueber der Kamera "glitt" so in einen fremden Raum (Kamerapendel aus doppeltod-ursache.md).
constexpr bool HeroMayStepCamera(bool onActivePath, CameraCell hero, CameraCell camera, s32 dx, s32 dy)
{
    return onActivePath && (SameCameraCell(hero, camera) || SameCameraCell(hero, CameraCell{camera.mX + dx, camera.mY + dy}));
}

// Darf ein Held einen Stein (Hand-, Film-, Glocken-, Demostein) benutzen? Nur in der aktuellen Kamerazelle:
// die Ressourcen des Steins (ABESTONE.BAN u. a.) laedt die Fabrik nur mit der Kamera, in deren Zelle sein TLV liegt.
constexpr bool HeroMayUseStone(bool onActivePath, CameraCell hero, CameraCell camera)
{
    return onActivePath && SameCameraCell(hero, camera);
}
