#pragma once

#include <cstdio>
#include <vector>

#include "../AliveLibCommon/Netplay/NetplayArgs.hpp"

// COOP: Netzwerk-Coop in AO: Kommandozeile, Lobby im Fenstertitel, Sitzungsschranke
// und Lockstep-Treiber. Nur im Build mit NETPLAY_COOP gelinkt; jede Aufrufstelle
// steht hinter #if NETPLAY_COOP.
namespace AO {

// Direkt nach GetGameAutoPlayer().ParseCommandLine (Game_Main_450050). Liest
// -host=PORT / -join=IP:PORT -code=XXXXXXXX und die -net*-Schalter, baut die
// Verbindung auf und haengt den Treiber an BaseGameAutoPlayer. Ohne Rolle: nichts.
// Fehler (Schalter, Spieldaten, Port): Log, Messagebox ohne -netbatch, Exit 4.
void CoopNetplayInit(const char* cmdLine);

// Rolle gesetzt (Host oder Gast).
bool CoopNetplayActive();

// Eine Lockstep-Sitzung laeuft (zwischen Schranke und Quit ins Menue).
bool CoopNetplayInSession();

// Sitzung laeuft und der Host hat nicht -coop_leash gesetzt (StartSession; frei ist Standard). Aufrufer nehmen CoopFreeRoam() aus CoopState.hpp.
bool CoopNetplayFreeRoam();

// COOP: Slot des lokalen Spielers: Host 0, Gast 1; ohne Netzwerkrolle 0.
u32 CoopNetplayLocalSlot();

// COOP: Antwort des Slots auf die Abfrage beim Abschnittswechsel (Task 11): kCoopYes bzw. kCoopNo in diesem Takt NEU
// gedrueckt, aus dem Lockstep-Frame (AE-Pad des Slots, field_C_held). Ausserhalb einer Sitzung beide false.
void CoopNetplayAnswer(u32 slot, bool& yes, bool& no);

// -netbatch ohne -netfmv: FMVs ueberspringen.
bool CoopNetplaySkipFmv();

// Laden waehlen darf nur der Host; beim Gast ist es gesperrt, er bekommt den Spielstand vom Host.
bool CoopNetplayBlocksLoad();

// Host: der im Menue gewaehlte Spielstand (kSaveSize Bytes), geht mit dem naechsten CoopNetplayBeginSession raus.
void CoopNetplaySetSaveToLoad(const void* data, size_t len);

// Meldet die Sperre in Log und Fenstertitel.
void CoopNetplayReportLoadBlocked();

// -netbot_menu_load: einmal vor der ersten Sitzung "Laden" waehlen und bestaetigen (Test des Ladeschutzes).
bool CoopNetplayBotMenuLoad();

// -netbatch: "Neues Spiel" im Hauptmenue automatisch waehlen, sobald verbunden.
bool CoopNetplayAutoStartNewGame();

// Sitzungsschranke in Menu::NewGameStart_47B9C0, nach dem Erzeugen von Abe 1 und
// vor SetActiveCam_444660. Blockiert (mit Event-Pumpe) bis zum Sitzungsstart.
// Host: sendet StartSession mit RNG-Indizes, gnFrameCount und fields.
// Gast: uebernimmt die Werte des Hosts und ueberschreibt fields (ApplyStartSession).
// save: auf beiden Seiten der zu ladende Spielstand, leer bei "Neues Spiel".
void CoopNetplayBeginSession(Netplay::MenuStartFields& fields, std::vector<u8>& save);

// Pause im Netzwerkspiel (Task 10): protokolliert "NETPLAY-PAUSE open|close slot=S tick=T".
// slot: das Pad (0 Host, 1 Gast), das die Pause geoeffnet hat; tick: Lockstep-Frame, dessen Pad
// zuletzt verbraucht wurde. Ausserhalb einer Sitzung ohne Wirkung.
void CoopNetplayPauseEvent(bool open, s32 slot);

// Zustandspruefsumme (Task 9): Objektzahl ohne eLoadingFile_39, je Objekt typeId und
// bei BaseAliveGameObject die sieben Felder aus Recorder::SaveObjectStates, getoetete
// und gerettete Mudokons, sSwitchStates, die fuenf RNG-Indizes und gnFrameCount.
u64 CoopStateHash();

// Dieselben Werte als Text, eine Zeile je Objekt (Index, Typ, Felder), damit ein fc
// zweier Dumps das erste abweichende Objekt zeigt.
void CoopWriteStateDump(FILE* fp);

} // namespace AO
