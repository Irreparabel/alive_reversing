#pragma once

#include "../Types.hpp"
#include "CameraCell.hpp"

// COOP: Menge der aktiven Kamerazellen eines Pfades ("frei im Abschnitt"). Header-only, engine-frei.
// Die Aufrufer fuellen sie je lebendem Slot mit der Zelle des Abe und der des gesteuerten Koerpers, dazu mit der
// Zelle der Simulationskamera: zwei Slots * zwei Zellen + Kamera = 5.
constexpr u32 kMaxActiveCells = 5;

struct ActiveCells final
{
    CameraCell mCells[kMaxActiveCells] = {};
    u32 mCount = 0;

    bool Contains(CameraCell cell) const
    {
        for (u32 i = 0; i < mCount; i++)
        {
            if (SameCameraCell(mCells[i], cell))
            {
                return true;
            }
        }
        return false;
    }

    // Duplikate, "keine Zelle" (auch nur auf einer Achse) und Ueberlauf werden ignoriert.
    void Add(CameraCell cell)
    {
        if (cell.mX == kNoCameraCell || cell.mY == kNoCameraCell || mCount >= kMaxActiveCells || Contains(cell))
        {
            return;
        }
        mCells[mCount++] = cell;
    }
};

// COOP: Die Kamerazelle zuerst, damit ein Ueberlauf sie nie verdraengt; danach die Zellen der Slots in der gegebenen
// Reihenfolge (Slot-Reihenfolge, auf beiden PCs gleich).
inline ActiveCells ActiveCellsWithCamera(CameraCell camera, const CameraCell* pSlotCells, u32 count)
{
    ActiveCells cells;
    cells.Add(camera);
    for (u32 i = 0; i < count; i++)
    {
        cells.Add(pSlotCells[i]);
    }
    return cells;
}

// COOP: Unterschied zweier Mengen: mLoad ist neu in after, mUnload ist aus before verschwunden.
struct CellDiff final
{
    ActiveCells mLoad;
    ActiveCells mUnload;
};

// Die Reihenfolge folgt der Eingabemenge, damit beide Rechner in derselben Reihenfolge laden und entladen.
inline CellDiff DiffCells(const ActiveCells& before, const ActiveCells& after)
{
    CellDiff diff;
    for (u32 i = 0; i < after.mCount; i++)
    {
        if (!before.Contains(after.mCells[i]))
        {
            diff.mLoad.Add(after.mCells[i]);
        }
    }
    for (u32 i = 0; i < before.mCount; i++)
    {
        if (!after.Contains(before.mCells[i]))
        {
            diff.mUnload.Add(before.mCells[i]);
        }
    }
    return diff;
}
