#pragma once

#include "../Types.hpp"

// COOP: Wem gehoert ein Mudokon? Header-only und engine-frei.
// Ein Mudokon gehoert dem Abe, der ihn zuletzt angesprochen hat, und bleibt bei ihm, bis der andere ihn anspricht.
// Ohne Besitzer (noch nie angesprochen) oder waehrend der Besitzer tot ist, zaehlt der naechste lebende Abe.

// speakerSlot: Slot des sprechenden Abe, -1 wenn keiner. heard: neues Gespraech, das dieser Mudokon hoert.
constexpr s32 MudokonOwnerAfterSpeech(s32 owner, s32 speakerSlot, bool heard)
{
    return (heard && speakerSlot >= 0) ? speakerSlot : owner;
}

// activeMask: Bit s = Held in Slot s lebt. Liefert den Slot, in dessen Namen der Mudokon handelt.
constexpr s32 MudokonEffectiveSlot(s32 owner, s32 nearestSlot, u32 activeMask)
{
    return (owner >= 0 && (activeMask & (1u << owner)) != 0) ? owner : nearestSlot;
}
