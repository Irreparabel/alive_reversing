#pragma once

#include "../Types.hpp"

// COOP: Kamerabesitzer (Spec 7, Plan Task 10). Header-only, engine-frei, zustandslos.
// Die Kamera gehoert dem ersten aktiven Slot in Slot-Reihenfolge; niemand aktiv ergibt 0.
// activeMask ist die Maske aus CoopActiveSlotMask(), die einzige Stelle, die entscheidet, ob ein Slot aktiv ist.
// Lebt Slot 0 nicht mehr, zieht der naechste lebende Slot die Kamera, sonst fror sie ein und der andere
// Held stuende an der Leine fest.
constexpr u32 SelectCameraOwnerSlot(u32 activeMask)
{
    for (u32 slot = 0; slot < 32; slot++)
    {
        if (activeMask & (1u << slot))
        {
            return slot;
        }
    }
    return 0;
}
