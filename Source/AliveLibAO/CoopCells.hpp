#pragma once

#include "../AliveLibCommon/Netplay/ActiveCells.hpp"
#include "FixedPoint.hpp"

// COOP: Zusatzzellen im freien Modus ("frei im Abschnitt", -coop_free). Nur im Coop-Build (CMake: NETPLAY_COOP).
// Die Simulation fuehrt eine auf beiden PCs gleiche Menge aktiver Kamerazellen: je lebendem Slot (in Slot-Reihenfolge,
// nie der lokale Spieler zuerst) die Zelle des Abe und die des gesteuerten Koerpers, dazu die Kamerazelle.
// Jede aktive Zelle ausser der Kamerazelle wird hier gebaut: eigene Kamera samt vier Nachbarn mit Ressourcen,
// blockierend geladen, danach ihre Objekte. Die Kamerazelle und ihre Nachbarn verwaltet Map wie bisher.
// Objekte verlassener Zellen raeumt diese Datei nicht ab (Task 6), sie gibt nur die Ressourcen frei.

namespace AO {

class Map;

// Aktive Zellen seit dem letzten CoopUpdateActiveCells; leer ohne freien Modus.
const ActiveCells& CoopActiveCells();

// Einmal je Simulationsframe vor den Objekt-Updates (Game_Loop_437630). Ohne CoopFreeRoam() gibt es nur frei.
void CoopUpdateActiveCells();

// Liegt die Weltposition in einer aktiven Zelle (die Kamerazelle eingeschlossen)?
bool CoopCellActive(FP xpos, FP ypos);

// Gibt alle Zusatzzellen frei (Pfad-/Levelwechsel, Spielstand zurueckgeschrieben, Map::Shutdown).
void CoopCellsFreeAll();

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
