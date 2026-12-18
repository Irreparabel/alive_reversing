#pragma once

#include "../Types.hpp"

// COOP: Wer hat die Pause geoeffnet. Header-only und engine-frei.
namespace Netplay {

// heldPad0/heldPad1: die in diesem Takt neu gedrueckten Tasten der beiden Pads.
// -1: keiner pausiert. Bei Gleichstand gewinnt Slot 0.
inline s32 PauseOwnerSlot(u32 heldPad0, u32 heldPad1, u32 pauseBit)
{
    if (heldPad0 & pauseBit)
    {
        return 0;
    }
    if (heldPad1 & pauseBit)
    {
        return 1;
    }
    return -1;
}

// Zaehlt Pad 1 (Slot 1) beim Oeffnen der Pause? Lokal nur mit zweitem Helden (ein streunendes Pad 2
// soll das Einzelspiel nicht pausieren). Im Netzwerkspiel immer: Pad 1 ist dort das echte Pad des Gastes,
// auch wenn nur ein Held registriert ist (Task-10-Review Minor 3). Beide Seiten kennen beide Werte.
inline bool PausePad1Counts(u32 heroCount, bool inNetplaySession)
{
    return inNetplaySession || heroCount > 1;
}

} // namespace Netplay
