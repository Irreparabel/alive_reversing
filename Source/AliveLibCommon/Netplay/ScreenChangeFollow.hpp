#pragma once

// COOP: Zieht dieser Held beim Bildschirmwechsel auf den neuen Pfad mit? Header-only, engine-frei,
// zustandslos.
//
// Upstream (Abe::vScreenChanged_422640) fragt das Global sControlledCharacter_50767C: der Held zieht
// mit, wenn der Spieler ihn unmittelbar steuert oder auf Elum reitet - Elum traegt dann seinen
// Koerper. Besitzt er gerade einen Gegner, bleibt sein Koerper stehen und zieht nicht mit.
//
// Im Koop ist dieselbe Frage pro Slot zu stellen. Der Verteiler Map::ScreenChange_4444D0
// (Map.cpp:807) laeuft ueber ALLE Objekte und steht ausserhalb jedes Kontextwaechters; dort meint
// das Global immer Spieler 1. Abe 2 blieb deshalb auf Level und Pfad seiner Erzeugung stehen (dem
// Menue, denn SetActiveCam setzt nur die Zielfelder der Karte), und
// BaseAnimatedWithPhysicsGameObject::VRender_417DA0 zeichnet nur, was auf dem aktiven Level und Pfad
// steht: Abe 2 war unsichtbar.
//
// controlled ist der gesteuerte Charakter DIESES Slots (CoopControlled(slot)), nicht das Global.
// Ohne gesteuerten Charakter zieht niemand mit - die Form am Global trifft dort nullptr == nullptr
// und zieht mit; erreichbar ist das nicht, denn die Slotablage eines lebenden registrierten Helden
// ist nie leer.
template <class T>
constexpr bool CoopFollowsScreenChange(const T* controlled, const T* self, const T* elum)
{
    if (!controlled)
    {
        return false;
    }
    return controlled == self || controlled == elum;
}

// COOP: Fuehrt ein Nicht-Held (besessener Slig; Elum mit Reiter zaehlt nicht) einen Pfadwechsel innerhalb des Levels
// an, zieht kein Held mit: der Unbeteiligte behielte seine Koordinaten und stuende auf dem fremden Pfad im Nichts.
// Beim Levelwechsel wird das alte Level entladen, dort bleibt es beim Mitziehen.
constexpr bool CoopStrangerChangesPath(bool pathTransition, bool levelChanges, bool pathChanges, bool triggerIsStranger)
{
    return pathTransition && !levelChanges && pathChanges && triggerIsStranger;
}

// COOP: Ein so zurueckgelassener Held steht still, bis die Kamera zurueckkommt: die Kollisionslinien gehoeren dem
// fremden Pfad. Der Besitzer selbst laeuft wie upstream weiter.
constexpr bool CoopHeroIsStranded(bool onActivePath, bool controlsStranger, bool otherControlsStranger)
{
    return !onActivePath && !controlsStranger && otherControlsStranger;
}

// COOP: Stirbt der Shrykull durch den Bildwechsel, wird sein Abe nur zurueckverwandelt, wenn es ihn noch gibt, er noch
// in der Verwandlung steckt und das Spiel weiterlaeuft. In Menue und Credits ist er schon zerstoert oder wird es gleich,
// beim Quickload darf die geladene Bewegung nicht ueberschrieben werden.
constexpr bool CoopShrykullMustRevert(bool heroExists, bool heroTransforming, bool levelIsMenuOrCredits)
{
    return heroExists && heroTransforming && !levelIsMenuOrCredits;
}
