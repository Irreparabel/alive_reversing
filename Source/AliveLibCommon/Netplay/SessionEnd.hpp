#pragma once

#include "../Types.hpp"
#include "StateHash.hpp"

// COOP: Entscheidungen am Sitzungsende (task-9-review Important 1, task-8-review M1).
// Header-only und engine-frei, damit netplay_unit_test sie ohne Engine prueft.
namespace Netplay {

// Der letzte Frame einer Sitzung ist meist kein regulaerer Pruefframe. Dann wird fuer ihn
// trotzdem eine Pruefsumme gebildet, sonst blieben bis zu interval Frames unverglichen.
// interval kommt aus dem Netz: bei 0 gibt es keine Pruefsummen.
inline bool NeedsFinalChecksum(u32 endFrame, u32 interval)
{
    return interval != 0 && !IsChecksumFrame(endFrame, interval);
}

// Der letzte Frame, den die lokale Seite eingeplant hat, wenn current Takte verbraucht sind.
inline u32 LastScheduledFrame(u32 current, u32 delay)
{
    return current + delay - 1;
}

// Eine Eingabe nach dem eigenen Sitzungsende mit einem Frame hinter dem zuletzt geplanten:
// Der Partner hat die Sitzung nicht am selben Frame beendet.
inline bool PartnerRanOn(u32 inputFrame, u32 lastScheduled)
{
    return inputFrame > lastScheduled;
}

// Der Host beginnt nach einem Sitzungsende erst, wenn die Abschlusspruefsumme des Gastes da ist.
// Danach sendet der Gast nichts mehr aus der alten Sitzung, StartSession trifft ihn also nie mittendrin.
inline bool HostMayStart(bool previousSessionEnded, bool guestFinalChecksumSeen)
{
    return !previousSessionEnded || guestFinalChecksumSeen;
}

// Wie lange der Host nach dem Sitzungsende hoechstens auf die Abschlusspruefsumme wartet
// (Task-10-Review Minor 2). Der Gast liegt hoechstens die Eingabeverzoegerung zurueck und sendet sie im
// selben Frame-Ende, in dem seine Sitzung endet; normal kommt sie nach Millisekunden. Steckt er in etwas
// Modalem (Messagebox, Fenster ziehen), haelt sein Netzwerk-Thread die Verbindung am Leben - ohne Limit
// wartete der Host dann unbegrenzt.
constexpr u32 kFinalChecksumTimeoutMs = 60000;

inline bool FinalChecksumOverdue(u64 waitedMs, u64 limitMs)
{
    return waitedMs >= limitMs;
}

} // namespace Netplay
