#pragma once

#include "../Types.hpp"
#include "CameraCell.hpp"
#include "NearestHero.hpp"

// COOP: "Im Bild?" relativ zur Kamera einer beliebigen Zelle ("frei im Abschnitt", Task 8). Header-only, engine-frei.
// Dieselbe Rechnung wie Map::Rect_Location_Relative_To_Active_Camera_4448C0, nur mit dem Kameraursprung der gegebenen
// Zelle statt der aktuellen Kamera: Ursprung = Zelle * Raster + (440, 240) wie in Map::GoTo_Camera_445050.
// Schmal: +-184/120 um den Ursprung, breit (width != 0 im Original): +-234/150.

// COOP: Gleiche Reihenfolge wie CameraPos (eCamCurrent_0 .. eCamRight_4), damit die Aufrufer umwandeln koennen.
enum class CellCameraPos : s32
{
    eCurrent = 0,
    eTop = 1,
    eBottom = 2,
    eLeft = 3,
    eRight = 4,
};

// COOP: Rechteck (x/y oben links, w/h unten rechts, ganze Weltkoordinaten) relativ zum Bild der Zelle.
constexpr CellCameraPos RectRelativeToCellCamera(CameraCell cell, s32 gridWidth, s32 gridHeight, s32 x, s32 y, s32 w, s32 h, bool wide)
{
    const s32 originX = cell.mX * gridWidth + 440;
    const s32 originY = cell.mY * gridHeight + 240;
    const s32 xTweak = wide ? 234 : 184;
    const s32 yTweak = wide ? 150 : 120;

    if (x > originX + xTweak)
    {
        return CellCameraPos::eRight;
    }
    if (y > originY + yTweak)
    {
        return CellCameraPos::eBottom;
    }
    if (w >= originX - xTweak)
    {
        return h < originY - yTweak ? CellCameraPos::eTop : CellCameraPos::eCurrent;
    }
    return CellCameraPos::eLeft;
}

// COOP: Punkt relativ zum Bild der Zelle (Map::Is_Point_In_Current_Camera_4449C0 baut dafuer ein Rechteck der Groesse 0).
constexpr CellCameraPos PointRelativeToCellCamera(CameraCell cell, s32 gridWidth, s32 gridHeight, s32 x, s32 y, bool wide)
{
    return RectRelativeToCellCamera(cell, gridWidth, gridHeight, x, y, x, y, wide);
}

// COOP: Ein Slot aus Sicht eines Gegners: steht sein Koerper (tot oder lebendig) auf dem aktiven Pfad, lebt er, in
// welcher Zelle steht sein gesteuerter Koerper, wo genau.
struct SightCandidate final
{
    bool mPresent;
    bool mAlive;
    CameraCell mCell;
    s32 mX;
    s32 mY;
};

// COOP: Wen ein Gegner im freien Modus "sieht" (Slig liest dafuer sControlledCharacter_50767C und sActiveHero_507678).
// Upstream steht der gesteuerte Koerper immer im Bild des Gegners, lebendig oder tot. Darum der Reihe nach:
// 1. der naechste lebende Slot, dessen Koerper in der Zelle des Gegners steht;
// 2. der naechste Slot, dessen (toter) Koerper dort liegt (der Gegner sieht seinen Erfolg, Brain_EnemyDead);
// 3. der naechste lebende Slot ueberhaupt.
// Gleichstand: kleinerer Slot (SelectNearestHero). -1, wenn keiner passt (der Aufrufer laesst dann alles wie es ist).
inline s32 SelectSightSlot(const SightCandidate* pSlots, u32 count, CameraCell observerCell, s32 x, s32 y)
{
    constexpr u32 kMaxSlots = 8;
    const u32 n = count < kMaxSlots ? count : kMaxSlots;
    for (u32 pass = 0; pass < 3; pass++)
    {
        HeroPos heroes[kMaxSlots] = {};
        for (u32 i = 0; i < n; i++)
        {
            const SightCandidate& c = pSlots[i];
            const bool inCell = c.mPresent && SameCameraCell(c.mCell, observerCell);
            const bool take = pass == 0 ? (inCell && c.mAlive) : pass == 1 ? inCell : (c.mPresent && c.mAlive);
            heroes[i] = HeroPos{c.mX, c.mY, take};
        }
        const s32 slot = SelectNearestHero(heroes, n, x, y);
        if (slot >= 0)
        {
            return slot;
        }
    }
    return -1;
}
