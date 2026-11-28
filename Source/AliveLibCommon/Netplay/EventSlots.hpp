#pragma once

#include "../Types.hpp"

// COOP: Ereignisplaetze mit einem Platz pro Spieler und Ereignistyp. Header-only
// und engine-frei, damit netplay_unit_test sie ohne Engine-Bibliothek prueft.
// Die erste Dimension ist die Doppelpufferung von Events.cpp: Broadcast schreibt in
// die inaktive Seite, Get liest aus der aktiven, Flip tauscht beide.
template <class TObj, u32 kPlayers = 2, u32 kEvents = 20>
class EventSlots final
{
public:
    // Ausserhalb des Bereichs liegende Indizes werden verworfen.
    void Broadcast(u32 player, u32 event, TObj obj)
    {
        if (player < kPlayers && event < kEvents)
        {
            mSlots[mActive ^ 1u][player][event] = obj;
        }
    }

    // Ausserhalb des Bereichs liegende Indizes liefern TObj{}.
    TObj Get(u32 player, u32 event) const
    {
        if (player < kPlayers && event < kEvents)
        {
            return mSlots[mActive][player][event];
        }
        return TObj{};
    }

    u32 PlayerCount() const
    {
        return kPlayers;
    }

    // Leert die aktive Seite (Events_Reset_Active_417320 ohne den Tausch).
    void ResetActive()
    {
        for (auto& player : mSlots[mActive])
        {
            for (auto& slot : player)
            {
                slot = TObj{};
            }
        }
    }

    void Flip()
    {
        mActive ^= 1u;
    }

    // Entfernt obj aus beiden Seiten (Event_Cancel_For_Obj_417350).
    void CancelForObj(TObj obj)
    {
        for (auto& side : mSlots)
        {
            for (auto& player : side)
            {
                for (auto& slot : player)
                {
                    if (slot == obj)
                    {
                        slot = TObj{};
                    }
                }
            }
        }
    }

private:
    TObj mSlots[2][kPlayers][kEvents] = {};
    u32 mActive = 0;
};
