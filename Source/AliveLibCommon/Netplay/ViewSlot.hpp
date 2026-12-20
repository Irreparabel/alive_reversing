#pragma once

#include "../Types.hpp"
#include "CameraCell.hpp"

// COOP: Welches Bild zeigt dieser PC ("frei im Abschnitt", Task 7)? Header-only, engine-frei, zustandslos.
// Die Simulation (Kamera der Map, aktive Zellen) ist auf beiden PCs gleich; das angezeigte Bild ist reine Darstellung
// und darf nie in die Simulation zurueckwirken.

// COOP: Slot, dessen gesteuertem Koerper die Anzeige folgt. Im freien Modus der lokale Spieler (Host 0, Gast 1),
// sonst der Kameraeigner (gemeinsames Bild wie bisher).
constexpr u32 ViewSlot(bool freeRoam, u32 localSlot, u32 cameraOwnerSlot)
{
    return freeRoam ? localSlot : cameraOwnerSlot;
}

// COOP: Angezeigte Zelle. wanted = Zelle des gesteuerten Koerpers von ViewSlot; "ready" heisst, ihr Kamerabild ist
// geladen (Kamerazelle oder gebaute Zusatzzelle). Betritt der Koerper eine Zelle, die erst im naechsten Frame gebaut
// wird, bleibt das bisherige Bild stehen; gibt es keins mehr, zeigt der PC die Simulationskamera.
constexpr CameraCell ChooseViewCell(bool wantedReady, CameraCell wanted, bool previousReady, CameraCell previous, CameraCell simCamera)
{
    return wantedReady ? wanted : (previousReady ? previous : simCamera);
}
