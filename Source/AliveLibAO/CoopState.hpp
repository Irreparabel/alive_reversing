#pragma once

#include "../AliveLibCommon/Netplay/CameraCell.hpp"
#include "../AliveLibCommon/Netplay/CameraOwner.hpp"
#include "../AliveLibCommon/Netplay/CoopPlayers.hpp"
#include "../AliveLibCommon/Netplay/ExclusiveLock.hpp"
#include "../AliveLibCommon/Netplay/FirstMatchingHero.hpp"
#include "../AliveLibCommon/Netplay/HeroAlive.hpp"
#include "../AliveLibCommon/Netplay/HeroSnapshot.hpp"
#include "../AliveLibCommon/Netplay/NearestHero.hpp"
#include "../AliveLibCommon/Netplay/PullAlong.hpp"
#include "../AliveLibCommon/Netplay/RespawnPlan.hpp"
#include "../AliveLibCommon/Netplay/ScopedSlotValue.hpp"
#include "../AliveLibCommon/Netplay/ScreenChangeFollow.hpp"
#include <array>
#include "FixedPoint.hpp"

namespace AO {

class Abe;
class BaseAliveGameObject;
class BaseAnimatedWithPhysicsGameObject;
class BaseGameObject;
class BirdPortal;
class Mudokon;

// COOP: einziger neuer Zustandshalter des Zwei-Spieler-Coop in AO
struct CoopState final
{
    CoopPlayers<Abe*> mPlayers;
    // Absicht pro Slot an der Zellgrenze: 0 = keine, -1 = links, +1 = rechts. Wird von jedem Helden
    // in seinem eigenen MapFollowMe_401D30 jedes Frame neu geschrieben, bevor die Leine velx nullt.
    s32 mBorderIntent[kMaxCoopPlayers] = {};
    // Pruefpunkt-Schnappschuss pro Slot; ersetzt beim Coop-Respawn den SaveData-Rueckgriff.
    std::array<HeroSnapshot, kMaxCoopPlayers> mSnapshots = {};
    // Einhalter-Sperre: Auf Elum reitet nur ein Held zur Zeit. Sie reglementiert nur die Zuweisung, nicht die
    // Steuerung. Possession braucht keine Sperre: je Opfer ein Held (CoopPossessionTaken).
    ExclusiveLock mElum;
    // Gesteuerter Charakter pro Slot: der eigene Abe, oder bei Possession das besessene Objekt bzw.
    // der Elum. sControlledCharacter_50767C ist einwertig, also braucht jeder Slot seine eigene
    // Ablage; ScopedSlotValue tauscht sie fuer die Dauer des Heldenupdates ein und schreibt zurueck.
    BaseAliveGameObject* mControlled[kMaxCoopPlayers] = {};
    // Frames, in denen kein steuernder Slot in der Kamerazelle stand (Kamera-Rueckfall, Netplay/CameraCell.hpp).
    s32 mCameraFallbackFrames = 0;
    u32 mCameraFallbackLastFrame = 0; // gnFrameCount des letzten Aufrufs (Zaehler nur ueber zusammenhaengende Frames)
    // Frei im Abschnitt: ein Pfad-/Levelwechsel wartet darauf, dass beide Slots den Ankunftspunkt als Speicherpunkt
    // bekommen (CoopSettleArrival). mArrivalSlot: Slot des Ausloesers (nur am Bildschirmrand bekannt), sonst -1; den
    // Anker waehlt SelectArrivalAnchor (Netplay/RespawnPlan.hpp) unter den Slots, deren Koerper im neuen Bild steht.
    bool mArrivalPending = false;
    s32 mArrivalSlot = -1;
};

CoopState& Coop();

// COOP: Freies Bewegen innerhalb eines Pfads: Netzwerksitzung und kein -coop_leash beim Host (frei ist Standard).
// Einzelspieler, lokaler Koop und ohne NETPLAY_COOP immer false.
bool CoopFreeRoam();

// COOP: Besitzt ein anderer Held pObj, oder chantet er gerade darauf? Jeder Held darf ein eigenes Opfer haben.
bool CoopPossessionTaken(const BaseGameObject* pObj, const Abe* hero);

// COOP: Raeumt den Zustand einer Vorsitzung: Pruefpunkt-Schnappschuesse, Grenzabsichten, beide Sperren und die
// Ablage des gesteuerten Charakters pro Slot. Die Spielertabelle bleibt unberuehrt (die Helden registrieren und
// entfernen sich selbst). Laeuft am Anfang von CoopSetUpHeroes, also bei neuem Spiel, Spielstand-Laden und dem
// ersten Abe aus der Factory - ohne das uebersteht ein Pruefpunkt der Vorsitzung "neues Spiel" (Review A-C2).
void CoopResetState();

// COOP: Erzeugt den zweiten Abe, registriert ihn auf Slot 1 mit Pad-Index 1 und liefert ihn.
// Liefert nullptr, wenn Slot 1 belegt ist (die Aufrufstelle behandelt das als "schon vorhanden").
// Slot 0 muss vorher belegt sein, sonst nimmt Register() den ersten freien Slot.
Abe* CoopSpawnSecondHero(FP xpos, FP ypos);

// COOP: Registriert den ersten Abe auf Slot 0 mit Pad-Index 0 und erzeugt danach den zweiten
// Abe um den festen X-Versatz neben (xpos, ypos).
void CoopSetUpHeroes(Abe* pFirstHero, FP xpos, FP ypos);

// COOP: Verweis auf die Ablage des gesteuerten Charakters eines Slots, als Gegenstueck zu
// sControlledCharacter_50767C. Ausserhalb des Bereichs: ein Ablagefach, das nie gelesen wird,
// damit die Aufrufstelle keine Bereichspruefung braucht.
BaseAliveGameObject*& CoopControlled(u32 slot);

// COOP: Zieht dieser Held beim Bildschirmwechsel auf den neuen Pfad mit? Stellt die Frage von
// Abe::vScreenChanged_422640 an der Slotablage statt am ungewaechterten Global. Nicht registriert
// (Slot < 0): Upstream-Verhalten am Global, damit ein Abe ohne Slot genau wie bisher mitzieht.
bool CoopHeroFollowsScreenChange(Abe* pHero);

// COOP: Vom besessenen Objekt des Partners auf einem anderen Pfad zurueckgelassen (Netplay/ScreenChangeFollow.hpp).
// Nur im Coop-Build aufzurufen; sein Update faellt solange aus.
bool CoopHeroStranded(Abe& hero);

// COOP: Kamerazelle eines Objekts bzw. der aktuellen Kamera (Netplay/CameraCell.hpp) und ob das Objekt auf dem
// aktiven Pfad steht. Nur im Coop-Build aufzurufen.
CameraCell CoopCellOf(const BaseAnimatedWithPhysicsGameObject& obj);
CameraCell CoopCurrentCameraCell();
bool CoopOnActivePath(const BaseAliveGameObject& obj);

// COOP: Zelle eines beliebigen Objekts (Netplay/ObjectCell.hpp), {kNoCameraCell, 0} = keiner zugeordnet.
// Nur im Coop-Build.
CameraCell CoopObjectCell(const BaseGameObject& obj);

// COOP: Kameranummer der Zelle im aktiven Pfad (Name aus der Pfadressource), -1 ausserhalb des Pfades oder ohne
// Kamera. Nur im Coop-Build.
s32 CoopCameraNumberAt(CameraCell cell);

// COOP: Kamera-Rueckfall (StepCameraFallback): einmal je Frame im Update des Kameraeigners aufrufen. Steht laenger als
// kCameraFallbackFrames kein steuernder Slot in der Kamerazelle, springt die Kamera (SetActiveCam, ohne Versatz) auf
// die Zelle des ersten aktiven Slots mit Kamera. Nur im Coop-Build.
void CoopCameraFallback();

// COOP: Task 8, Slig-Sehen im freien Modus: Slot, den ein Gegner bei (xpos, ypos) sieht (Netplay/CellCamera.hpp
// SelectSightSlot ueber die gesteuerten Koerper), -1 wenn keiner passt. Nur im Coop-Build.
s32 CoopSightSlot(FP xpos, FP ypos);

// COOP: Bit s ist gesetzt, wenn Slot s belegt ist UND sein Held nicht eDead_Bit3 ist.
// Einzige Stelle, die entscheidet, ob ein Slot "aktiv" ist; 0, wenn niemand lebt.
u32 CoopActiveSlotMask();

// COOP: true, wenn der laufende Heldentod den Elum in Ruhe lassen muss (Regel: Netplay/ElumSurvival.hpp).
bool CoopElumSurvivesDeath();

// COOP: Mit zwei Abes hoeren mehrere Mudokons gleichzeitig (Upstream: hoechstens einer).
bool CoopMudokonGroups();
// COOP: Mudokon-Besitz (Regel: Netplay/MudokonOwner.hpp).
// CoopNoteAbeSpeech merkt sich im Helden- bzw. Reiter-Kontext, welcher Abe gerade gesprochen hat.
void CoopNoteAbeSpeech();
// Held, in dessen Namen dieser Mudokon jetzt handelt; aktualisiert dabei den Besitzer. Lebt niemand, sActiveHero_507678.
Abe* CoopMudokonHero(Mudokon& mud);
// COOP: Task 8, hoert der Zuhoerer GameSpeak? Upstream: er steht im Bild (Map::Is_Point_In_Current_Camera_4449C0 mit
// width). Im freien Modus: er steht im Bild der Zelle des zuletzt sprechenden Abe (der Ruf geht nicht durch Waende
// anderer Bildschirme); ist kein Sprecher bekannt, im Bild einer aktiven Zelle. Nur im Coop-Build.
s16 CoopHearsSpeech(const BaseAnimatedWithPhysicsGameObject& listener, s16 width);
// COOP: Task 8, dasselbe fuer Is_In_Current_Camera_417CC0() == eCamCurrent_0 (Begrenzungsrechteck, Elum).
bool CoopObjHearsSpeech(BaseAnimatedWithPhysicsGameObject& listener);
void CoopForgetMudokon(const BaseGameObject* pMud);

// COOP: true, wenn pObj gerade in der Hand eines Helden liegt. So ein Gegenstand darf nicht von aussen
// geloescht werden (Todes-Reset des Partners), sonst zeigt Abe::field_198_pThrowable ins Leere.
bool CoopIsHeldThrowable(const BaseGameObject* pObj);

// COOP: Nimmt dem Helden den Gegenstand aus der Hand (eigener Tod, Versetzen, Pfadwechsel) und legt ihn
// wie ToKnockback_422D90 in den Vorrat zurueck: VToDead allein zieht ihn nicht aus ThrowableArray ab, und solange
// dort etwas steht, gibt kein Sack mehr etwas her. Ohne Gegenstand passiert nichts.
void CoopDropHeldThrowable(Abe& hero);

// COOP: Slot, dessen Held die Kamera zieht: der erste aktive Slot, 0 wenn niemand lebt. Duenne Bindung an
// SelectCameraOwnerSlot(CoopActiveSlotMask()); Regel "Kamera beim ersten lebenden Slot", im Spiel noch nicht bewertet.
u32 CoopCameraOwnerSlot();

// COOP: Naechster lebender Abe zu (xpos, ypos), nullptr wenn keiner lebt. Bei nur einem
// registrierten Helden derselbe Held, auf den sActiveHero_507678 heute zeigt.
Abe* CoopNearestHeroTo(FP xpos, FP ypos);

// COOP: Zielheld der Gegner-KI, die bei (xpos, ypos) steht; der Ersatz fuer sActiveHero_507678
// ausserhalb eines Helden-Updates, wo der Kontextwaechter nicht greift (Spec 5.5.5).
// Das ist der naechste lebende Abe; lebt keiner mehr, sActiveHero_507678 selbst. Dieser
// Rueckgriff ist wichtig: so verhaelt sich der Bildschritt, in dem beide Abes tot sind, genau
// wie ohne Coop - die Gesundheitspruefungen der Aufrufstellen greifen auf dem toten Helden,
// statt dass die KI in einen Nullzeiger laeuft.
Abe* CoopAiTargetHero(FP xpos, FP ypos);

// COOP: Task 8, Ziel einer Falle, die upstream fest sActiveHero_507678 nimmt (Bienen): im freien Modus
// CoopAiTargetHero (zuerst der Abe in ihrer Zelle), sonst sActiveHero_507678 wie upstream.
Abe* CoopFreeRoamTargetHero(FP xpos, FP ypos);

// COOP: Task 8, erster Slot (Slot-Reihenfolge) mit lebendem Helden, dessen gesteuerter Koerper im Rechteck steht
// (Grenzen eingeschlossen, ganze Weltkoordinaten), -1 wenn keiner. Fuer Regeln, die upstream nur
// sControlledCharacter_50767C pruefen (unsichtbarer Schalter, Sicherheitstuer). Nur im Coop-Build.
s32 CoopSlotBodyInRect(s32 left, s32 top, s32 right, s32 bottom);

// COOP: Task 8 (Review I2), Ziel eines Chant-Ausloesers (Sicherheitskugel, Klaue): Slot + 1 des Helden, der das
// Ereignis gesendet hat (0 = kein Held), und der Held dazu. CoopChantTarget gibt im freien Modus den gemerkten Helden
// zurueck, wenn es ihn gibt, sonst pFallback (upstream sActiveHero_507678 bzw. das bisherige Ziel). Nur im Coop-Build.
s16 CoopEventHeroSlotPlusOne(BaseGameObject* pEventObj);
Abe* CoopChantTarget(s16 slotPlusOne, Abe* pFallback);

// COOP: Held, der gerade eine Tuer benutzt (Motion_156/157), der Ersatz fuer das fest auf Abe 1
// zeigende sActiveHero_507678 in Door und Map. Gehen beide durch, gewinnt der kleinere Slot; geht
// keiner durch, ist es sActiveHero_507678 (kann nach dem Tod eines Abe nullptr sein, Aufrufer pruefen).
Abe* CoopDoorHero();

// COOP: Vogelportal und Shrykull laufen ausserhalb der Helden-Updates, arbeiten aber fuer einen bestimmten Abe.
// Lebt der gemerkte Held nicht mehr, sActiveHero_507678.
void CoopSetPortalHero(const Abe* hero);
Abe* CoopPortalHero();
// Gemerkt pro Shrykull-Objekt; CoopForgetShrykull gehoert in dessen Destruktor.
void CoopSetShrykullHero(const BaseGameObject* pShrykull, const Abe* hero);
Abe* CoopShrykullHero(const BaseGameObject* pShrykull);
// Nur der gemerkte Abe, ohne Rueckfall; nullptr, wenn es ihn nicht mehr gibt.
Abe* CoopRememberedShrykullHero(const BaseGameObject* pShrykull);
void CoopForgetShrykull(const BaseGameObject* pShrykull);
// Der singende Abe (bevorzugt sActiveHero_507678), sonst sActiveHero_507678.
Abe* CoopChantingHero();
// Gehoert in den Destruktor des Vogelportals: wer noch hineinspringt, bricht ab.
void CoopOnPortalGone(const BirdPortal* pPortal);
// Nach einer Portalreise: den anderen lebenden Abe neben den Reisenden setzen.
void CoopBringPartnerTo(const Abe& leader);

// COOP: Held, der auf dem Bodenschalter steht (trigger_by Abe), der Ersatz fuer sActiveHero_507678 in
// FootSwitch; nullptr, wenn keiner steht. Prueft jeden lebenden Helden mit derselben Bedingung.
// pTrigger ist die Auswahl pro Held: true, wenn dieser Held den Schalter ausloest.
Abe* CoopHeroTriggering(bool (*pTrigger)(const Abe& hero, void* ctx), void* ctx);

// COOP: Slot des Helden, der dieses Objekt gerade steuert (reitet bzw. besitzt), -1 wenn keiner.
// Der Elum-Update laeuft damit im Kontext seines Reiters statt fest im Kontext von Abe 1.
s32 CoopRiderSlot(const BaseGameObject* pObj);

// COOP: Nach einem Kamerawechsel: steht ein aktiver Held im neuen Bild und ein anderer nicht, wird dieser zum
// Anker gesetzt (neben ihn, faellt auf die Linie). Aufzurufen, nachdem die neue Kamera aktiv ist.
// Gefahrene Helden (Elum, besessen) bleiben unberuehrt.
void CoopPullHeroesAlong();

// COOP: Was tut dieser tote Held beim Respawn? Siehe RespawnPlan.hpp. Bei eJoinPartner und eWait ist *ppPartner der
// andere Held. Nur im Coop-Build aufzurufen; ohne Slot (nicht registriert) immer eReload.
RespawnPlan CoopRespawnPlanFor(const Abe& self, const Abe** ppPartner);
// COOP: Soll der Tod dieses Helden die Welt zuruecksetzen? Siehe DeathResetsWorld.
bool CoopDeathResetsWorld(const Abe& self);

// COOP: Stellt den Respawn-Ort von hero neben partner ein (Zonenfeld, gespeicherte Karte = aktuelle Karte), damit
// Motion_61_Respawn_42CD20 Schritt 1 ihn dort absetzt, statt am Pruefpunkt. Kein Kartenwechsel, kein Neustart.
void CoopPrepareRespawnBeside(Abe& hero, const Abe& partner);

// COOP: eOwnCheckpoint - stellt den Schnappschuss des Slots wieder her, wenn er im aktiven Pfad liegt
// (OwnCheckpointReachable). false: nichts angefasst, der Aufrufer setzt den Held neben den Partner.
bool CoopRestoreOwnCheckpoint(u32 slot, Abe& hero);

// COOP: Steht der Held im Respawn schon an seinem Ort (Schritt 1 ist gelaufen)? Dann zaehlt seine Zelle im freien
// Modus zu den aktiven Zellen (CoopCells), obwohl er noch nicht als aktiv gilt.
bool CoopRespawnPlaced(const Abe& hero);

// COOP: Frei im Abschnitt - Pfad-/Levelwechsel vormerken (Map::ScreenChange_4444D0). pTrigger: der Ausloeser des
// Wechsels (Held, gerittener Elum, besessener Gegner) oder nullptr. Ohne CoopFreeRoam() ohne Wirkung.
void CoopNoteArrival(const BaseAliveGameObject* pTrigger);
// COOP: Einmal je Frame (Game_Loop_437630): ist der Ankommende abgesetzt (ArrivalCheckpointReady), beide
// Speicherpunkte setzen.
void CoopSettleArrival();
// COOP: Beide Slots bekommen den Ankunftspunkt als Speicherpunkt (Schnappschuss mit Ort, Kamera, Pfad und Level des
// Ankommenden; Steine und Bewegung bleiben die eigenen). Anker (SelectArrivalAnchor): der vorgemerkte Ausloeser, wenn
// er lebt und im neuen Bild steht, sonst der erste lebende Slot, dessen Koerper in der neuen Kamerazelle steht; steht
// dort niemand, bleibt die Ankunft vorgemerkt. Loescht die Vormerkung. Spec "Tod und Respawn im Netzwerkspiel".
void CoopSetCheckpointsOnArrival();

// COOP: Das Objekt, das dieser Held gerade besitzt (Possession), sonst nullptr; ohne Slot immer nullptr.
// Nimmt zuerst die Ablage des Slots, im eigenen Kontext des Helden (sActiveHero_507678 == hero) auch das Global.
BaseAliveGameObject* CoopPossessedBy(const Abe* hero);

// COOP: Identitaetsfrage "ist dieses Objekt einer der Helden?", der Ersatz fuer
// "pObj == sActiveHero_507678", das nur Abe 1 erkennt. Nimmt BaseGameObject*, weil die
// Aufrufstellen Zeiger auf das Ziel bzw. den gesteuerten Charakter vergleichen; verglichen
// wird der hochgecastete Abe* der Spielertabelle, nie ein heruntergecasteter Fremdzeiger.
bool CoopIsHero(const BaseGameObject* pObj);

// COOP: Schreibt bzw. liest die Grenzabsicht eines Slots (ausserhalb des Bereichs: ignoriert bzw. 0).
void CoopSetBorderIntent(u32 slot, s32 dir);
s32 CoopBorderIntent(u32 slot);

// COOP: Schreibt den Schnappschuss des Helden in den Slot und setzt mValid (ausserhalb des Bereichs: ignoriert).
void CoopSaveHeroSnapshot(u32 slot, const Abe& hero);

// COOP: Schreibt den Schnappschuss des Slots zurueck in den Helden. Liefert false und ruehrt den
// Helden nicht an, wenn der Slot ausserhalb des Bereichs liegt oder noch kein Pruefpunkt erreicht wurde.
bool CoopRestoreHeroSnapshot(u32 slot, Abe& hero);

// COOP: Nimmt die Sperre fuer den Slot des Helden. Ist der Held in keinem Slot registriert, wird
// nichts gesperrt und true geliefert (Verhalten wie ohne Coop). false: ein anderer Held haelt sie.
bool CoopTryAcquire(ExclusiveLock& lock, const Abe* hero);

// COOP: Gibt die Sperre frei, wenn dieser Held sie haelt (unbekannter Held: ignoriert).
void CoopRelease(ExclusiveLock& lock, const Abe* hero);

// COOP: Gibt beide Sperren frei, wenn der Slot ihr Halter war. Aufzurufen, wenn der Held stirbt oder
// zerstoert wird, ohne vorher freigegeben zu haben; sonst bliebe die Sperre fuer den anderen Spieler zu.
// Muss VOR Unregister() laufen, danach ist der Slot des Helden nicht mehr zu ermitteln.
void CoopOnHeroGone(u32 slot);

// COOP: Faerbt Abe 2 waehrend seines Renders ein. field_10_anim.field_8_r/g/b taugen dafuer nicht,
// weil BaseAnimatedWithPhysicsGameObject::VRender sie jedes Bild aus field_C0_r/C2_g/C4_b neu setzt;
// die Level-Tints (SetTint_418750) schreiben dieselben Felder bei Levelwechsel neu.
// Deshalb: Felder fuer die Dauer des Renders absenken und danach wiederherstellen.
class CoopHeroTintScope final
{
public:
    explicit CoopHeroTintScope(Abe& abe);
    ~CoopHeroTintScope();

    CoopHeroTintScope(const CoopHeroTintScope&) = delete;
    CoopHeroTintScope& operator=(const CoopHeroTintScope&) = delete;

private:
    Abe& mAbe;
    bool mApplied = false;
    s16 mR = 0;
    s16 mG = 0;
    s16 mB = 0;
};

} // namespace AO
