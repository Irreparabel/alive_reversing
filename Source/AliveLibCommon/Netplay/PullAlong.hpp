#pragma once

#include "../Types.hpp"

// COOP: Nachziehen nach einem Kamerawechsel. Header-only und engine-frei.
// Wer den Wechsel ausloest, steht danach im neuen Bild; der andere Held steht noch in der alten Zelle und
// wird zu ihm gezogen. Der Anker ist der kleinste aktive Slot, der im Bild steht (fest, reihenfolgeunabhaengig);
// gezogen werden alle aktiven Slots, die nicht im Bild stehen. Ohne Held im Bild gibt es keinen Anker und
// niemanden zu ziehen. Tote Helden (nicht in activeMask) zaehlen weder als Anker noch als Ziel.
struct PullAlongDecision
{
    s32 anchorSlot;
    u32 pullMask;
};

constexpr PullAlongDecision DecidePullAlong(u32 inCamMask, u32 activeMask)
{
    const u32 inCamActive = inCamMask & activeMask;
    if (inCamActive == 0)
    {
        return {-1, 0};
    }
    s32 anchor = 0;
    while (((inCamActive >> anchor) & 1u) == 0)
    {
        anchor++;
    }
    return {anchor, activeMask & ~inCamActive};
}
