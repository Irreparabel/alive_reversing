#pragma once

#include "../AliveLibCommon/Netplay/CameraCell.hpp"
#include "FixedPoint.hpp"

// COOP: Anzeige folgt dem lokalen Spieler ("frei im Abschnitt", Task 7). Nur im Coop-Build (CMake: NETPLAY_COOP).
// Die Simulation rechnet weiter mit der Kamera der Map (Kameraeigner, auf beiden PCs gleich). Das Bild, das ein PC
// zeigt (Hintergrund im VRAM, FG1, Objekte, Umgebungston), folgt dem gesteuerten Koerper seines lokalen Slots
// (Netplay/ViewSlot.hpp). Nichts hier darf in die Simulation zurueckwirken: kein Objekt, keine Zufallszahl, keine
// Ressource im Ressourcen-Heap haengt an der Anzeige.

namespace AO {

class Abe;

class BaseGameObject;
class Camera;
class CameraSwapper;

// COOP: Einmal je Frame nach den Objekt-Updates, vor dem Zeichnen (Game_Loop_437630). Waehlt die angezeigte Zelle,
// laedt ihr Kamerabild in den VRAM (ohne Ressourcen-Heap), haelt Bildwechsel-Effekte der anderen Zelle aus dem Bild und
// stellt den Umgebungston auf die Nachbarn der angezeigten Zelle. Ohne CoopFreeRoam() ohne Wirkung.
void CoopUpdateView();

// COOP: Laedt CoopUpdateView gerade das Hintergrundbild? Nur im freien Modus in einem Level; im Menue und Abspann
// bleibt der freie Modus der Sitzung an, das Bild muss dort aber wie im Original geladen werden.
bool CoopViewOwnsBackground();

// COOP: Rahmen um das Zeichnen aller Objekte und des Hintergrunds. Im freien Modus:
// - vorher erhaelt jeder lebende Koerper auf dem aktiven Pfad die Animationsskalierung, die das Zeichnen sonst nur im
//   Bild setzt (BaseAliveGameObject liest sie in der Simulation) - fuer alle, unabhaengig vom Bild (Abe setzt sie
//   in Abe::vRender_420F30 selbst ohne Bildabfrage);
// - fuer die Dauer zeigt die Kamera der Map auf die angezeigte Zelle (Zeichnen und "im Bild?" relativ zu ihr);
// - danach stehen alle fuenf Zufallsindizes wieder wie vorher (Zeichnen zieht Zufallszahlen, z. B. Schriftflackern,
//   und welches Objekt gezeichnet wird, haengt jetzt vom lokalen Bild ab).
class CoopViewRenderScope final
{
public:
    CoopViewRenderScope();
    ~CoopViewRenderScope();

    CoopViewRenderScope(const CoopViewRenderScope&) = delete;
    CoopViewRenderScope& operator=(const CoopViewRenderScope&) = delete;

private:
    bool mApplied = false;
    bool mRng = false;
    u8 mRngState[5] = {};
    s16 mCamX = 0;
    s16 mCamY = 0;
    s16 mCamera = 0;
    FP mOffsetX = {};
    FP mOffsetY = {};
};

// COOP: Soll ein Objekt, dessen Bildschirmkoordinaten relativ zu dieser Zelle berechnet wurden, jetzt nicht gezeichnet
// werden? true nur im freien Modus, wenn die Zelle gueltig ist und nicht die Kamerazelle (beim Zeichnen: die
// angezeigte Zelle). Reine Darstellung.
bool CoopViewHidesCell(CameraCell cell);

// COOP: Abschluss-Review D-1 - ist pFade die bildschirmfuellende Blende (DeathFadeOut, Abe::field_158_pDeathFadeout) des
// Helden eines anderen Slots (Tod, Handstein)? Dann zeichnet dieser PC sie nicht; der andere spielt weiter. Nur Anzeige:
// DeathFadeOut::VRender_419ED0 rechnet field_6E_bDone trotzdem (die Simulation liest es). Ohne freien Modus false.
bool CoopViewHidesPartnerFade(const BaseGameObject* pFade);

// COOP: Die Blende eines Helden merken (Tod, Handstein), auch nachdem er den Zeiger auf sie losgelassen hat (Einblenden
// nach dem Respawn). Nur Anzeige.
void CoopViewTagHeroFade(const Abe& hero, const BaseGameObject* pFade);
void CoopViewUntagFade(const BaseGameObject* pFade);

// COOP: Objekte, die Bildschirmkoordinaten beim Bau zwischenspeichern (Blut, Zap-Linie), merken sich die Kamerazelle
// des Baus in field_E_padding (sie haben eine Weltposition, ObjectCell liest das Feld bei ihnen nicht) und werden in
// einer anderen angezeigten Zelle nicht gezeichnet.
void CoopViewStampAnchor(BaseGameObject& obj);
bool CoopViewHidesAnchored(const BaseGameObject& obj);

// COOP: Versatz (Bildschirmpunkte, PSX-Breite) von der Kamera des Baus zur Kamera beim Zeichnen; 0 ohne freien Modus
// oder ohne gemerkte Zelle. Fuer Objekte, deren Teilchen sich in Bildschirmkoordinaten bewegen (Blut).
void CoopViewAnchorShift(const BaseGameObject& obj, s32& dx, s32& dy);

// COOP: ScreenManager::DecompressCameraToVRam_407110 hat den VRAM-Hintergrund ueberschrieben (Simulation: FMV-Ende,
// Pfadwechsel mit Blende); CoopUpdateView laedt das angezeigte Bild neu.
void CoopViewNoteVramWritten();

// COOP: Map::Start_Sounds_For_Objects_In_Near_Cameras_4467D0 hat den Umgebungston auf die Simulationskamera gestellt.
void CoopViewNoteSimAmbience();

// COOP: Ein Bildwechsel-Effekt des freien Modus (zaehlt nicht in sNumCamSwappers_507668) beginnt bzw. endet; target
// ist die neue Kamerazelle. Er blendet nur auf dem PC, der diese Zelle gerade erst anzeigt.
void CoopViewSwapperStarted(CameraSwapper* pSwapper, CameraCell target);
void CoopViewSwapperEnded(CameraSwapper* pSwapper);

// COOP: Kamera (mit geladenem Bild) einer Zelle des aktiven Pfades: Kamerazelle, ihre Nachbarn oder gebaute
// Zusatzzelle samt Nachbarn; sonst nullptr.
Camera* CoopViewCameraOf(CameraCell cell);

} // namespace AO
