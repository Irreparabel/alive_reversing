#pragma once

#include "../Types.hpp"

// COOP: Auswahl "welcher Held loest das aus?" fuer Tueren und Bodenschalter. Header-only und
// engine-frei, damit netplay_unit_test sie ohne Engine-Bibliothek prueft.
// Die Aufrufstelle baut eine Bitmaske (Bit n = Held in Slot n erfuellt die Bedingung); gewaehlt
// wird der kleinste Slot, damit die Wahl bei zwei Treffern fest und reihenfolgeunabhaengig ist.
// -1, wenn kein Held trifft; die Aufrufstelle entscheidet dann ueber den Rueckgriff.
inline s32 SelectFirstMatchingSlot(u32 matchMask)
{
    for (u32 slot = 0; slot < 32u; slot++)
    {
        if (matchMask & (1u << slot))
        {
            return static_cast<s32>(slot);
        }
    }
    return -1;
}
