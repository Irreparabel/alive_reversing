#pragma once

#include "../Types.hpp"

// COOP: Leine an der Kamerazellgrenze (Spec 5.5.4 und 3.7). Header-only, engine-frei, zustandslos.
// Die Schwellen 256 und 624 und die Richtungsabfragen stammen aus BaseAliveGameObject::MapFollowMe_401D30.

// true, wenn dieser Held die Zelle nicht verlassen darf: er ist nicht der Kamerafolger und
// steht in der linken (< 256) bzw. rechten (> 624) Randzone der Zelle und laeuft hinaus.
constexpr bool IsCellExitBlocked(s32 snappedLocalX, s32 velXSign, bool bIsCameraFollower)
{
    return !bIsCameraFollower && ((snappedLocalX < 256 && velXSign < 0) || (snappedLocalX > 624 && velXSign > 0));
}

// true nur, wenn mindestens ein Spieler aktiv ist und alle aktiven Spieler bereit sind.
constexpr bool IsPathChangeAllowed(u32 readyMask, u32 activeMask)
{
    return activeMask != 0 && (readyMask & activeMask) == activeMask;
}
