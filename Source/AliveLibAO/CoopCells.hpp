#pragma once

#include "../AliveLibCommon/Netplay/ActiveCells.hpp"
#include "FixedPoint.hpp"

// COOP: Zusatzzellen im freien Modus ("frei im Abschnitt", Standard im Netzwerkspiel, aus mit -coop_leash). Nur im Coop-Build (CMake: NETPLAY_COOP).
// Die Simulation fuehrt eine auf beiden PCs gleiche Menge aktiver Kamerazellen: je lebendem Slot (in Slot-Reihenfolge,
// nie der lokale Spieler zuerst) die Zelle des Abe und die des gesteuerten Koerpers, dazu die Kamerazelle.
// Jede aktive Zelle ausser der Kamerazelle wird hier gebaut: eigene Kamera samt vier Nachbarn mit Ressourcen,
// blockierend geladen, danach ihre Objekte. Die Kamerazelle und ihre Nachbarn verwaltet Map wie bisher.
// Beim Bildwechsel (Map::ScreenChange_4444D0) behalten Objekte aktiver Zellen ihren Zustand (kein VScreenChanged,
// ObjectCell.hpp KeepsOnScreenChange). Faellt eine Zelle ohne Bildwechsel aus der Menge, bekommen ihre Objekte hier
// VScreenChanged wie beim Bildwechsel; wer ihn ueberlebt (Gegner, Fallen), laeuft wie im Original ausser Sicht weiter.

namespace AO {

class Map;
class Camera;

// Aktive Zellen seit dem letzten CoopUpdateActiveCells; leer ohne freien Modus.
const ActiveCells& CoopActiveCells();

// Einmal je Simulationsframe vor den Objekt-Updates (Game_Loop_437630). Ohne CoopFreeRoam() gibt es nur frei.
void CoopUpdateActiveCells();

// Liegt die Weltposition in einer aktiven Zelle (die Kamerazelle eingeschlossen)?
bool CoopCellActive(FP xpos, FP ypos);

// Gibt alle Zusatzzellen frei (Pfad-/Levelwechsel, Spielstand zurueckgeschrieben, Map::Shutdown).
void CoopCellsFreeAll();

// COOP: Ressourcen-Kamera einer gebauten Zusatzzelle oder eines ihrer Nachbarn (mit .CAM), sonst nullptr. Nur lesen.
Camera* CoopCellResourceCamera(CameraCell cell);

// COOP: FG1 (Vordergrund) einer Zelle aus ihrer Kamera bauen, falls fuer diese Zelle noch keins lebt. Die FG1 tragen
// die Zelle als Bauzelle (field_E_padding), bleiben also beim Bildwechsel, solange die Zelle aktiv ist, und werden nur
// gezeichnet, wenn ihre Zelle angezeigt wird. Auf beiden PCs gleich (Simulation); implementiert in Map.cpp.
void CoopCreateCellFG1s(Camera* pCamera, CameraCell cell);

// COOP: Vor der VScreenChanged-Schleife in Map::ScreenChange_4444D0. true nur im freien Modus bei einem Wechsel im
// selben Level und Pfad ohne zurueckgeschriebenen Spielstand; dann ist CoopScreenChangeAfter() die aktive Menge nach
// dem Wechsel (Zielzelle der Kamera, der Ausloeser eines Schritts schon in der Zielzelle).
bool CoopScreenChangeBegin();
const ActiveCells& CoopScreenChangeAfter();

// COOP: Nach der Schleife, vor GoTo_Camera_445050. Gleicher Pfad: die neue Menge gilt. Sonst leer; bei Pfad-/
// Levelwechsel verlieren die Ueberlebenden ihre Bauzelle. kept = Objekte ohne VScreenChanged (nur Log).
void CoopScreenChangeEnd(bool samePath, s32 kept);

// COOP: Baukontext fuer Map::Loader_446590(ConstructObject_0) im freien Modus. Factories und Konstruktoren suchen
// relativ zur aktuellen Kamera (Slig-Grenzen, Lift-Punkte, Honig, Vogelportal); fuer die Dauer des Baus zeigen
// field_20/22_camX/Y_idx, field_4_current_camera und field_2C_camera_offset deshalb auf die gebaute Zelle.
class CoopBuildContextScope final
{
public:
    CoopBuildContextScope(Map& map, s16 camX, s16 camY, bool enabled);
    ~CoopBuildContextScope();

    CoopBuildContextScope(const CoopBuildContextScope&) = delete;
    CoopBuildContextScope& operator=(const CoopBuildContextScope&) = delete;

private:
    Map& mMap;
    bool mApplied = false;
    s16 mCamX = 0;
    s16 mCamY = 0;
    s16 mCamera = 0;
    FP mOffsetX = {};
    FP mOffsetY = {};
};

} // namespace AO
