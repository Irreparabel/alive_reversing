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

} // namespace Netplay
