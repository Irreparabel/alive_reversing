#pragma once

#include "../AliveLibCommon/Netplay/TravelPrompts.hpp"

// COOP: Abfrage beim Abschnittswechsel im Spiel ("frei im Abschnitt", Task 11). Nur im Coop-Build (CMake: NETPLAY_COOP).
// Jeder Weg in einen anderen Pfad oder ein anderes Level (Bildschirmrand, Tuer, Brunnen, Portal) fragt im freien Modus
// den anderen Spieler (docs/KAMERA-ABFRAGEN.md, Abschnitt "Abfrage beim Abschnittswechsel"). Entscheidungen fallen in
// der Simulation, aus dem Lockstep-Frame (kCoopYes/kCoopNo); nur der Text wird je lokalem Slot gezeichnet.

struct PrimHeader;

namespace AO {

class Abe;
class BaseAliveGameObject;

// COOP: Was der Ausgang mit dem Wartenden tun soll.
enum class CoopGate
{
    eGo,   // durchlassen (kein freier Modus, Ziel im selben Pfad, oder der andere hat zugestimmt)
    eWait, // stehen bleiben bzw. in Tuer/Brunnen/Portal warten
    eBack, // aus Tuer bzw. Brunnen wieder herauskommen (abgelehnt oder selbst abgebrochen)
};

// COOP: Raeumt Abfragen, Zustimmungen und eine laufende Reise (CoopResetState: neues Spiel, Spielstand).
void CoopResetTravel();

// COOP: Einmal je Frame am Anfang von Game_Loop_437630 (Simulation, auf beiden PCs gleich): StepTravelPrompts fuer
// beide Slots, Antworten aus dem Lockstep-Frame (CoopNetplayAnswer). Ohne CoopFreeRoam() ohne Wirkung.
void CoopStepTravelPrompts();

// COOP: Der Ausgang fragt, ob body (Held oder gerittener Elum) jetzt nach exit darf. Merkt den Wartenden fuer den
// naechsten CoopStepTravelPrompts. eGo im freien Modus nur einmal je Zustimmung; danach laeuft die Reise.
CoopGate CoopTravelGate(const BaseAliveGameObject& body, const TravelExit& exit);

// COOP: Steht body auf einem PathTransition-Feld, das in einen anderen Pfad oder ein anderes Level fuehrt? Dann exit.
bool CoopPathExitAt(const BaseAliveGameObject& body, TravelExit& exit);

// COOP: Map::ScreenChange_Common nach dem Kamerawechsel. pathChanged: Pfad oder Level hat gewechselt; sliceCam: ueber
// einen Rand (field_18_pAliveObj ist der Ausloeser). Am Rand stehen die Mitreisenden sofort neben dem Ausloeser; bei
// Tuer, Brunnen und Portal warten sie unsichtbar, bis der Reisende abgesetzt ist (CoopTravelArrived), denn bis dahin hat
// er noch Koordinaten des alten Pfades. Ohne Abfrage (oben/unten, in der Luft, Respawn, Handstein) werden Wartende aus
// Tuer, Brunnen und Portal geholt; ueber einen Rand reisen alle gemeinsam.
// Eine laufende Reise gilt nur, wenn der Wechsel in ihr Ziel fuehrt (am Rand: vom Reisenden ausgeloest); sonst wird
// sie abgebrochen. Herausgeholte ohne Ausloeser warten unsichtbar, bis die Kamera nach oldLevel/oldPath zurueckkehrt.
void CoopTravelOnScreenChange(bool pathChanged, bool sliceCam, s16 oldLevel, s16 oldPath);

// COOP: Direkt vor Map::ScreenChange_4444D0 (nach allen Updates): eine Zustimmung am Rand loest den Wechsel aus, wenn
// der Anfragende noch auf demselben Feld steht (task-11-rereview N3).
void CoopTravelBeforeScreenChange();

// COOP: Der Reisende ist im neuen Pfad abgesetzt (Tuer, Brunnen, Portal): die anderen lebenden Abes landen neben ihm.
// false, wenn keine Reise dieses Helden ansteht.
bool CoopTravelArrived(const Abe& hero);

// COOP: Eine Reise laeuft noch (zwischen Zustimmung und Absetzen). Solange setzt CoopSettleArrival keine Speicherpunkte:
// die Mitreisenden stehen bis dahin auf Koordinaten des alten Pfades (task-9-rereview, Minor 2).
bool CoopTravelPending();

// COOP: Wird der Slot gerade gefragt? (Bot -netbot_answer)
bool CoopTravelPromptAsks(u32 slot);

// COOP: Text der Abfrage fuer den lokalen Slot zeichnen. Nur Anzeige: liest den Simulationszustand, schreibt keinen.
// Aufruf innerhalb CoopViewRenderScope (Zufallsindizes werden danach zurueckgesetzt).
void CoopDrawTravelPrompt(PrimHeader** ppOt);

} // namespace AO
