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

// COOP: Pfadnummer 0 bedeutet Pfad 1 (Map::GoTo_Camera_445050).
inline s16 CoopNormalizePath(s16 path)
{
    return path ? path : 1;
}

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

// COOP: Abschluss-Review E-C1/B-I3 - im freien Modus gewinnt die erste Kamera-Anforderung eines Frames. true, wenn in
// diesem Frame schon ein Kamerawechsel ansteht: Tuer, Brunnen, Portal und Handstein warten dann einen Frame (sie fragen
// das vor ihrer Anforderung und vor einer Reiseabfrage, damit kein Ja verbraucht wird). Ohne freien Modus false.
bool CoopCamRequestPending();

// COOP: Abschluss-Review B-I1 - der Handstein von reader hat in diesem Frame die Kamera angefordert (Vorschau oder
// Rueckkehr). Beim folgenden Wechsel in einen anderen Pfad zieht kein Held mit (CoopHeroFollowsScreenChange); die anderen
// warten unsichtbar an ihrem Ort, bis die Kamera zurueckkehrt (CoopTravelOnScreenChange).
void CoopNoteHandstoneCamRequest(const Abe& reader);
bool CoopHandstoneCamRequestThisFrame();

// COOP: Abschluss-Review B-I3 - Tuer-Nummer der Tuer-Anforderung dieses Frames fuer den Tuerzweig von GoTo_Camera_445050
// (-1: keine). Ersetzt dort im freien Modus die Suche nach "irgendeinem Helden in einer Tuer".
void CoopNoteDoorCamRequest(s16 doorId);
s16 CoopDoorCamRequestId();

// COOP: Abschluss-Review B-I2 - darf trigger (Held oder gerittener Elum) ohne Abfrage nach level/path wechseln? Nein,
// solange ein anderer lebender Slot einen Gegner besitzt oder einen Elum reitet, der den Wechsel nicht uebersteht
// (Levelwechsel, Lines, Desert Pfad 9, Elum.cpp vScreenChange_411340). Einen anderen Elum-Reiter nimmt die Reise mit.
bool CoopForcedTripBlocked(const BaseAliveGameObject& trigger, s16 level, s16 path);

// COOP: Abschluss-Review B-I2 - Elum wird zerstoert: wer ihn noch steuert, steuert wieder seinen Abe (kein haengender
// Zeiger in Coop().mControlled). Nur im freien Modus.
void CoopOnElumGone(const BaseAliveGameObject* pElum);

// COOP: Text der Abfrage fuer den lokalen Slot zeichnen. Nur Anzeige: liest den Simulationszustand, schreibt keinen.
// Aufruf innerhalb CoopViewRenderScope (Zufallsindizes werden danach zurueckgesetzt).
void CoopDrawTravelPrompt(PrimHeader** ppOt);

} // namespace AO
