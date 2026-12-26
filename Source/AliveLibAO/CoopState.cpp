#include "stdafx_ao.h"
#include "CoopState.hpp"
#include "../AliveLibCommon/Netplay/ElumSurvival.hpp"
#include "../AliveLibCommon/Netplay/MudokonOwner.hpp"
#include "../AliveLibCommon/Netplay/ObjectCell.hpp"
#include "../AliveLibCommon/Netplay/CellCamera.hpp"
#include <unordered_map>
#include "Abe.hpp"
#include "Mudokon.hpp"
#include "GameSpeak.hpp"
#include "Elum.hpp"
#include "Throwable.hpp"
#include "Grenade.hpp" // gInfiniteGrenades_5076EC
#include "Game.hpp"
#if NETPLAY_COOP
#include "Map.hpp" // Kartenzustand: Spawn-Diagnose und Pfadwechsel
#include "CoopCamera.hpp" // Task 8
#include "CoopNetplay.hpp"
#include "CoopTravel.hpp" // Task 11
#endif
#include "stdlib.hpp"

namespace AO {

namespace {
struct MudokonEntry final
{
    s32 mOwnerSlot = -1;
    u32 mHeardSpeech = 0;
};

// COOP: nur Nachschlagen, nie durchlaufen - die Reihenfolge der Zeiger darf im Lockstep keine Rolle spielen.
std::unordered_map<const BaseGameObject*, MudokonEntry> sMudokons;
u32 sSpeechCount = 0;
s32 sPortalHeroSlot = -1;
// Pro Shrykull-Objekt, zwei Abes koennen gleichzeitig verwandelt sein. Nur Nachschlagen, nie durchlaufen.
std::unordered_map<const BaseGameObject*, s32> sShrykullHeroSlots;
s32 sSpeakerSlot = -1;
} // namespace

CoopState& Coop()
{
    static CoopState sCoop;
    return sCoop;
}

// Abe 2 steht um diesen Versatz neben Abe 1, damit beide nicht deckungsgleich starten.
static constexpr s32 kSecondHeroOffsetX = 24;

static constexpr u32 kFirstHeroPad = 0;  // Tastatur
static constexpr u32 kSecondHeroPad = 1; // Gamepad
static constexpr s32 kFirstHeroSlot = 0;
static constexpr s32 kSecondHeroSlot = 1;

bool CoopFreeRoam()
{
#if NETPLAY_COOP
    return CoopNetplayFreeRoam();
#else
    return false;
#endif
}

BaseAliveGameObject*& CoopControlled(u32 slot)
{
    static BaseAliveGameObject* sOutOfRange = nullptr;
    if (slot >= kMaxCoopPlayers)
    {
        sOutOfRange = nullptr;
        return sOutOfRange;
    }
    return Coop().mControlled[slot];
}

#if NETPLAY_COOP
// COOP: weder Held noch Elum, also etwa ein besessener Slig.
static bool CoopIsStranger(const BaseGameObject* pObj)
{
    return pObj && !CoopIsHero(pObj) && pObj != static_cast<const BaseGameObject*>(gElum_507680);
}
#endif

bool CoopHeroFollowsScreenChange(Abe* pHero)
{
    const s32 slot = Coop().mPlayers.SlotOf(pHero);
    const BaseAliveGameObject* pControlled = slot >= 0
        ? CoopControlled(static_cast<u32>(slot))
        : sControlledCharacter_50767C;
#if NETPLAY_COOP
    const BaseAliveGameObject* pTrigger = gMap_507BA8.field_18_pAliveObj;
    if (slot >= 0
        && CoopStrangerChangesPath(gMap_507BA8.field_6_state == Map::CamChangeStates::eSliceCam_1,
                                   gMap_507BA8.field_0_current_level != gMap_507BA8.field_A_level,
                                   gMap_507BA8.field_2_current_path != gMap_507BA8.field_C_path,
                                   CoopIsStranger(pTrigger)))
    {
        return false;
    }
    // COOP: Abschluss-Review B-I1 - eine Handstein-Vorschau in einem anderen Pfad (oder ihre Rueckkehr) zieht im freien
    // Modus niemanden mit, auch den Lesenden nicht: alle behalten den Pfad ihrer Koordinaten. Die anderen warten
    // unsichtbar an ihrem Ort (CoopTravelOnScreenChange), der Lesende steht unsichtbar im Handstein-Zustand.
    if (slot >= 0 && CoopHandstoneCamRequestThisFrame()
        && (gMap_507BA8.field_0_current_level != gMap_507BA8.field_A_level || gMap_507BA8.field_2_current_path != CoopNormalizePath(gMap_507BA8.field_C_path)))
    {
        return false;
    }
#endif
    return CoopFollowsScreenChange<BaseAliveGameObject>(pControlled, pHero, gElum_507680);
}

#if NETPLAY_COOP
bool CoopHeroStranded(Abe& hero)
{
    const s32 slot = Coop().mPlayers.SlotOf(&hero);
    if (slot < 0)
    {
        return false;
    }
    bool otherControlsStranger = false;
    for (u32 other = 0; other < kMaxCoopPlayers; other++)
    {
        if (static_cast<s32>(other) != slot && CoopIsStranger(CoopControlled(other)))
        {
            otherControlsStranger = true;
        }
    }
    const bool onActivePath = hero.field_B2_lvl_number == gMap_507BA8.field_0_current_level
                           && hero.field_B0_path_number == gMap_507BA8.field_2_current_path;
    return CoopHeroIsStranded(onActivePath, CoopIsStranger(CoopControlled(static_cast<u32>(slot))), otherControlsStranger);
}

CameraCell CoopCellOf(const BaseAnimatedWithPhysicsGameObject& obj)
{
    if (!gMap_507BA8.field_D4_pPathData)
    {
        return CameraCell{kNoCameraCell, kNoCameraCell};
    }
    return CameraCellOf(FP_GetExponent(obj.field_A8_xpos), FP_GetExponent(obj.field_AC_ypos),
                        gMap_507BA8.field_D4_pPathData->field_C_grid_width, gMap_507BA8.field_D4_pPathData->field_E_grid_height);
}

CameraCell CoopObjectCell(const BaseGameObject& obj)
{
    const bool hasPosition = obj.field_6_flags.Get(BaseGameObject::eIsBaseAnimatedWithPhysicsObj_Bit5);
    const CameraCell positionCell = hasPosition ? CoopCellOf(static_cast<const BaseAnimatedWithPhysicsGameObject&>(obj)) : CameraCell{};
    return ObjectCell(hasPosition, positionCell, UnpackHomeCell(obj.field_E_padding, gMap_507BA8.field_24_max_cams_x));
}

CameraCell CoopCurrentCameraCell()
{
    return CameraCell{gMap_507BA8.field_20_camX_idx, gMap_507BA8.field_22_camY_idx};
}

bool CoopOnActivePath(const BaseAliveGameObject& obj)
{
    return obj.field_B2_lvl_number == gMap_507BA8.field_0_current_level && obj.field_B0_path_number == gMap_507BA8.field_2_current_path;
}

// COOP: Kameranummer der Zelle im aktiven Pfad wie in Map::Create_Camera_445BE0 / Handle_PathTransition_444DD0
// (Name aus der Pfadressource, leerer Name = keine Kamera); -1 ausserhalb des Pfades oder ohne Kamera.
s32 CoopCameraNumberAt(CameraCell cell)
{
    if (cell.mX < 0 || cell.mY < 0 || cell.mX >= gMap_507BA8.field_24_max_cams_x || cell.mY >= gMap_507BA8.field_26_max_cams_y)
    {
        return -1;
    }
    const u8* pPathRes = *gMap_507BA8.GetPathResourceBlockPtr(gMap_507BA8.field_2_current_path);
    const auto pName = reinterpret_cast<const CameraName*>(pPathRes + sizeof(CameraName) * (cell.mX + cell.mY * gMap_507BA8.field_24_max_cams_x));
    if (!pName->name[0])
    {
        return -1;
    }
    return 1 * (pName->name[7] - '0') + 10 * (pName->name[6] - '0');
}

void CoopCameraFallback()
{
    const u32 activeMask = CoopActiveSlotMask();
    // Kamerawechsel in Arbeit, oder ein Held haelt die Kamera absichtlich woanders (Stein) bzw. ist im Respawn oder
    // besitzt einen Gegner (die Kamera folgt dann dem Gegner nach Upstream-Regeln): Rueckfall ruht.
    bool blocked = gMap_507BA8.field_6_state != Map::CamChangeStates::eInactive_0;
    CameraFallbackSlot slots[kMaxCoopPlayers] = {};
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        Abe* pHero = Coop().mPlayers.HeroAt(slot);
        if (!pHero)
        {
            continue;
        }
        const s16 motion = pHero->field_FC_current_motion;
        // COOP: Task 9, im freien Modus haelt ein Held im Respawn die Kamera nicht fest, ausser er ist ihr Eigner
        // (beide tot): stirbt der Kameraeigner, zieht der Rueckfall die Kamera zum ersten lebenden Slot.
        const bool respawnBlocks = motion == eAbeMotions::Motion_61_Respawn_42CD20 && (!CoopFreeRoam() || slot == CoopCameraOwnerSlot());
        if (motion == eAbeMotions::Motion_88_HandstoneBegin_430590 || motion == eAbeMotions::Motion_89_HandstoneEnd_430E80
            || respawnBlocks || CoopIsStranger(CoopControlled(slot)))
        {
            blocked = true;
        }
        // Wer reitet, steuert den Elum: dessen Zelle zaehlt.
        const BaseAliveGameObject* pDriver = (gElum_507680 && CoopControlled(slot) == static_cast<BaseAliveGameObject*>(gElum_507680))
            ? static_cast<const BaseAliveGameObject*>(gElum_507680)
            : pHero;
        // COOP: Im freien Modus haelt der Rueckfall die Kamera beim Eigner; der andere zaehlt nicht.
        const bool counts = !CoopFreeRoam() || slot == CoopCameraOwnerSlot();
        slots[slot].mDriving = counts && (activeMask & (1u << slot)) != 0 && CoopOnActivePath(*pDriver);
        if (slots[slot].mDriving)
        {
            slots[slot].mCell = CoopCellOf(*pDriver);
            slots[slot].mCellHasCamera = CoopCameraNumberAt(slots[slot].mCell) >= 0;
        }
    }

    const s32 counter = CameraFallbackCounterAfterGap(Coop().mCameraFallbackFrames, Coop().mCameraFallbackLastFrame, gnFrameCount_507670);
    Coop().mCameraFallbackLastFrame = gnFrameCount_507670;
    const CameraFallbackResult result = StepCameraFallback(slots, kMaxCoopPlayers, CoopCurrentCameraCell(), blocked, counter);
    Coop().mCameraFallbackFrames = result.mCounter;
    if (result.mTargetSlot < 0)
    {
        return;
    }
    const CameraCell target = slots[result.mTargetSlot].mCell;
    const s32 cam = CoopCameraNumberAt(target);
    LOG_INFO("COOPDIAG CameraFallback slot " << result.mTargetSlot << " zelle " << target.mX << "/" << target.mY << " kamera " << cam
             << " vorher zelle " << gMap_507BA8.field_20_camX_idx << "/" << gMap_507BA8.field_22_camY_idx << " cam " << gMap_507BA8.field_4_current_camera);
    gMap_507BA8.SetActiveCam_444660(gMap_507BA8.field_0_current_level, gMap_507BA8.field_2_current_path, static_cast<s16>(cam), CameraSwapEffects::eInstantChange_0, 0, 0);
}

s32 CoopSightSlot(FP xpos, FP ypos)
{
    if (!gMap_507BA8.field_D4_pPathData)
    {
        return -1;
    }
    const u32 activeMask = CoopActiveSlotMask();
    SightCandidate slots[kMaxCoopPlayers] = {};
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        Abe* pHero = Coop().mPlayers.HeroAt(slot);
        BaseAliveGameObject* pBody = CoopControlled(slot) ? CoopControlled(slot) : pHero;
        // Anwesend: der Koerper steht (tot oder lebendig) auf dem aktiven Pfad; ein Held im Respawn zaehlt nicht.
        const bool present = pHero && pBody && !pHero->field_6_flags.Get(BaseGameObject::eDead_Bit3)
                          && pHero->field_FC_current_motion != eAbeMotions::Motion_61_Respawn_42CD20 && CoopOnActivePath(*pBody);
        slots[slot].mPresent = present;
        slots[slot].mAlive = present && (activeMask & (1u << slot)) != 0;
        slots[slot].mCell = present ? CoopCellOf(*pBody) : CameraCell{kNoCameraCell, kNoCameraCell};
        slots[slot].mX = present ? FP_GetExponent(pBody->field_A8_xpos) : 0;
        slots[slot].mY = present ? FP_GetExponent(pBody->field_AC_ypos) : 0;
    }
    const CameraCell observerCell = CameraCellOf(FP_GetExponent(xpos), FP_GetExponent(ypos), gMap_507BA8.field_D4_pPathData->field_C_grid_width, gMap_507BA8.field_D4_pPathData->field_E_grid_height);
    return SelectSightSlot(slots, kMaxCoopPlayers, observerCell, FP_GetExponent(xpos), FP_GetExponent(ypos));
}
#endif

Abe* CoopSpawnSecondHero(FP xpos, FP ypos)
{
    if (Coop().mPlayers.HeroAt(kSecondHeroSlot))
    {
#if NETPLAY_COOP
        LOG_INFO("COOPDIAG SpawnSecondHero abbruch slotBelegt");
#endif
        return nullptr;
    }

    Abe* pAbe = ao_new<Abe>();
    if (!pAbe)
    {
        return nullptr;
    }

    // COOP: Abe::ctor_420770 setzt sControlledCharacter_50767C auf sich selbst (Abe.cpp:1015,
    // ausserhalb jedes #if-Blocks) und ueberschreibt damit den Wert von Abe 1. Fuer Abe 2 gehoert
    // dieser Wert in seinen Slot, nicht ins Global: ungewaechtert meint es weiter Spieler 1, genau
    // wie sActiveHero_507678. Der Wert von vor dem Konstruktor ist genau dieser Zeiger, er wird
    // deshalb auf jedem Rueckgabepfad wiederhergestellt.
    BaseAliveGameObject* const pControlledBefore = sControlledCharacter_50767C;
    pAbe->ctor_420770(55888, 85, 57, 55);
    sControlledCharacter_50767C = pControlledBefore;
    pAbe->field_A8_xpos = xpos;
    pAbe->field_AC_ypos = ypos;

    if (!Coop().mPlayers.Register(pAbe, kSecondHeroPad) || Coop().mPlayers.SlotOf(pAbe) != kSecondHeroSlot)
    {
        // Slot 0 war nicht belegt oder kein Slot frei: kein halb registrierter Held.
        Coop().mPlayers.Unregister(pAbe);
        pAbe->field_6_flags.Set(BaseGameObject::eDead_Bit3);
#if NETPLAY_COOP
        LOG_INFO("COOPDIAG SpawnSecondHero abbruch registerFehlgeschlagen");
#endif
        return nullptr;
    }
    CoopSetBorderIntent(kSecondHeroSlot, 0); // Register loescht die Grenzabsicht des Slots
    CoopControlled(kSecondHeroSlot) = pAbe;   // Spieler 2 steuert zu Anfang seinen eigenen Abe
#if NETPLAY_COOP
    LOG_INFO("COOPDIAG SpawnSecondHero ok"
             << " x " << FP_GetExponent(pAbe->field_A8_xpos)
             << " y " << FP_GetExponent(pAbe->field_AC_ypos)
             << " heldPfad " << pAbe->field_B0_path_number
             << " heldLevel " << static_cast<s32>(pAbe->field_B2_lvl_number)
             << " karteAktuellLevel " << static_cast<s32>(gMap_507BA8.field_0_current_level)
             << " karteAktuellPfad " << gMap_507BA8.field_2_current_path
             << " karteZielLevel " << static_cast<s32>(gMap_507BA8.field_A_level)
             << " karteZielPfad " << gMap_507BA8.field_C_path);
#endif
    return pAbe;
}

void CoopResetState()
{
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        Coop().mSnapshots[slot] = HeroSnapshot{};
        Coop().mBorderIntent[slot] = 0;
        Coop().mControlled[slot] = nullptr;
    }
    Coop().mCameraFallbackFrames = 0;
    Coop().mCameraFallbackLastFrame = 0;
    Coop().mArrivalPending = false;
    Coop().mArrivalSlot = -1;
    Coop().mElum.ForceRelease();
    sMudokons.clear();
    sSpeakerSlot = -1;
    sSpeechCount = 0;
    sPortalHeroSlot = -1;
    sShrykullHeroSlots.clear();
#if NETPLAY_COOP
    CoopResetTravel(); // COOP: Task 11
#endif
}

void CoopSetUpHeroes(Abe* pFirstHero, FP xpos, FP ypos)
{
    CoopResetState(); // COOP: nichts aus einer frueheren Sitzung uebernehmen
    if (!Coop().mPlayers.Register(pFirstHero, kFirstHeroPad))
    {
        // Schon registriert: sein gesteuerter Charakter war eben mit geleert worden, zurueck auf ihn selbst.
        const s32 existingSlot = Coop().mPlayers.SlotOf(pFirstHero);
        if (existingSlot >= 0)
        {
            CoopControlled(static_cast<u32>(existingSlot)) = pFirstHero;
        }
        return;
    }
    CoopSetBorderIntent(kFirstHeroSlot, 0);      // Register loescht die Grenzabsicht des Slots
    CoopControlled(kFirstHeroSlot) = pFirstHero; // Spieler 1 steuert zu Anfang seinen eigenen Abe
    CoopSpawnSecondHero(xpos + FP_FromInteger(kSecondHeroOffsetX), ypos);
}

u32 CoopActiveSlotMask()
{
    u32 mask = 0;
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        Abe* pHero = Coop().mPlayers.HeroAt(slot);
        if (pHero && IsHeroActive(pHero->field_6_flags.Get(BaseGameObject::eDead_Bit3), pHero->field_100_health > FP_FromInteger(0), pHero->field_FC_current_motion == eAbeMotions::Motion_61_Respawn_42CD20))
        {
            mask |= (1u << slot);
        }
    }
    return mask;
}

u32 CoopCameraOwnerSlot()
{
    return SelectCameraOwnerSlot(CoopActiveSlotMask());
}

Abe* CoopNearestHeroTo(FP xpos, FP ypos)
{
    const u32 activeMask = CoopActiveSlotMask();

    HeroPos heroes[kMaxCoopPlayers] = {};
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        const Abe* pHero = Coop().mPlayers.HeroAt(slot);
        heroes[slot].mX = pHero ? FP_GetExponent(pHero->field_A8_xpos) : 0;
        heroes[slot].mY = pHero ? FP_GetExponent(pHero->field_AC_ypos) : 0;
        heroes[slot].mAlive = (activeMask & (1u << slot)) != 0;
    }

    const s32 nearest = SelectNearestHero(heroes, kMaxCoopPlayers, FP_GetExponent(xpos), FP_GetExponent(ypos));
    return nearest >= 0 ? Coop().mPlayers.HeroAt(static_cast<u32>(nearest)) : nullptr;
}

Abe* CoopAiTargetHero(FP xpos, FP ypos)
{
#if NETPLAY_COOP
    // COOP: Task 8, im freien Modus zuerst der lebende Abe in der Zelle des Gegners (Netplay/CellCamera.hpp
    // SelectSightSlot), sonst der naechste; upstream steht der Held immer im Bild des Gegners.
    if (CoopFreeRoam() && gMap_507BA8.field_D4_pPathData)
    {
        const u32 activeMask = CoopActiveSlotMask();
        SightCandidate heroes[kMaxCoopPlayers] = {};
        for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
        {
            const Abe* pHero = Coop().mPlayers.HeroAt(slot);
            // Abschluss-Review E-I1: wer nicht auf dem aktiven Pfad steht (geparkt waehrend einer Reise, Handstein-Vorschau),
            // ist kein Ziel - seine Koordinaten gehoeren zu einem anderen Pfad.
            const bool alive = pHero && (activeMask & (1u << slot)) != 0 && CoopOnActivePath(*pHero);
            heroes[slot] = SightCandidate{alive, alive, alive ? CoopCellOf(*pHero) : CameraCell{kNoCameraCell, kNoCameraCell},
                                          alive ? FP_GetExponent(pHero->field_A8_xpos) : 0, alive ? FP_GetExponent(pHero->field_AC_ypos) : 0};
        }
        const CameraCell cell = CameraCellOf(FP_GetExponent(xpos), FP_GetExponent(ypos), gMap_507BA8.field_D4_pPathData->field_C_grid_width, gMap_507BA8.field_D4_pPathData->field_E_grid_height);
        const s32 slot = SelectSightSlot(heroes, kMaxCoopPlayers, cell, FP_GetExponent(xpos), FP_GetExponent(ypos));
        return slot >= 0 ? Coop().mPlayers.HeroAt(static_cast<u32>(slot)) : sActiveHero_507678;
    }
#endif
    Abe* pNearest = CoopNearestHeroTo(xpos, ypos);
    return pNearest ? pNearest : sActiveHero_507678;
}

Abe* CoopFreeRoamTargetHero(FP xpos, FP ypos)
{
#if NETPLAY_COOP
    if (CoopFreeRoam())
    {
        return CoopAiTargetHero(xpos, ypos);
    }
#else
    (void) xpos;
    (void) ypos;
#endif
    return sActiveHero_507678;
}

#if NETPLAY_COOP
s16 CoopEventHeroSlotPlusOne(BaseGameObject* pEventObj)
{
    if (!pEventObj || pEventObj->field_4_typeId != Types::eAbe_43)
    {
        return 0;
    }
    const s32 slot = Coop().mPlayers.SlotOf(static_cast<Abe*>(pEventObj));
    return static_cast<s16>(slot < 0 ? 0 : slot + 1);
}

Abe* CoopChantTarget(s16 slotPlusOne, Abe* pFallback)
{
    if (!CoopFreeRoam() || slotPlusOne <= 0 || static_cast<u32>(slotPlusOne) > kMaxCoopPlayers)
    {
        return pFallback;
    }
    Abe* pHero = Coop().mPlayers.HeroAt(static_cast<u32>(slotPlusOne - 1));
    return pHero ? pHero : pFallback;
}

s32 CoopSlotBodyInRect(s32 left, s32 top, s32 right, s32 bottom)
{
    const u32 activeMask = CoopActiveSlotMask();
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        const BaseAliveGameObject* pBody = CoopControlled(slot);
        if (!pBody || !(activeMask & (1u << slot)) || (CoopFreeRoam() && !CoopOnActivePath(*pBody))) // Abschluss-Review E-I1
        {
            continue;
        }
        const s32 x = FP_GetExponent(pBody->field_A8_xpos);
        const s32 y = FP_GetExponent(pBody->field_AC_ypos);
        if (x >= left && x <= right && y >= top && y <= bottom)
        {
            return static_cast<s32>(slot);
        }
    }
    return -1;
}
#endif

Abe* CoopDoorHero()
{
    u32 mask = 0;
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        const Abe* pHero = Coop().mPlayers.HeroAt(slot);
        if (pHero && (pHero->field_FC_current_motion == eAbeMotions::Motion_156_DoorEnter_42D370 || pHero->field_FC_current_motion == eAbeMotions::Motion_157_DoorExit_42D780))
        {
            mask |= (1u << slot);
        }
    }
    const s32 slot = SelectFirstMatchingSlot(mask);
    return slot >= 0 ? Coop().mPlayers.HeroAt(static_cast<u32>(slot)) : sActiveHero_507678;
}

Abe* CoopHeroTriggering(bool (*pTrigger)(const Abe& hero, void* ctx), void* ctx)
{
    const u32 activeMask = CoopActiveSlotMask();
    u32 mask = 0;
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        const Abe* pHero = Coop().mPlayers.HeroAt(slot);
        if (pHero && (activeMask & (1u << slot)) && pTrigger(*pHero, ctx))
        {
            mask |= (1u << slot);
        }
    }
    const s32 slot = SelectFirstMatchingSlot(mask);
    return slot >= 0 ? Coop().mPlayers.HeroAt(static_cast<u32>(slot)) : nullptr;
}

s32 CoopRiderSlot(const BaseGameObject* pObj)
{
    if (!pObj)
    {
        return -1;
    }
    u32 mask = 0;
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        if (static_cast<const BaseGameObject*>(CoopControlled(slot)) == pObj && Coop().mPlayers.HeroAt(slot))
        {
            mask |= (1u << slot);
        }
    }
    return SelectFirstMatchingSlot(mask);
}

bool CoopPossessionTaken(const BaseGameObject* pObj, const Abe* hero)
{
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        const Abe* pOther = Coop().mPlayers.HeroAt(slot);
        if (pOther && pOther != hero
            && (static_cast<const BaseGameObject*>(CoopControlled(slot)) == pObj || static_cast<const BaseGameObject*>(pOther->field_18C_pObjToPossess) == pObj))
        {
            return true;
        }
    }
    return false;
}

bool CoopElumSurvivesDeath()
{
    return ElumSurvivesHeroDeath(CoopActiveSlotMask(), CoopRiderSlot(gElum_507680));
}

bool CoopIsHeldThrowable(const BaseGameObject* pObj)
{
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        const Abe* pHero = Coop().mPlayers.HeroAt(slot);
        if (pHero && static_cast<const BaseGameObject*>(pHero->field_198_pThrowable) == pObj)
        {
            return true;
        }
    }
    return false;
}

void CoopDropHeldThrowable(Abe& hero)
{
    if (!hero.field_198_pThrowable)
    {
        return;
    }
    hero.field_198_pThrowable->VToDead();
    hero.field_198_pThrowable = nullptr;
    if (gInfiniteGrenades_5076EC == 0)
    {
        hero.field_19C_throwable_count++;
    }
}

void CoopNoteAbeSpeech()
{
    sSpeakerSlot = Coop().mPlayers.SlotOf(sActiveHero_507678);
    sSpeechCount++;
}

bool CoopMudokonGroups()
{
    return Coop().mPlayers.Count() > 1;
}

Abe* CoopMudokonHero(Mudokon& mud)
{
    // Ein neu gesehener Mudokon kennt aeltere Rufe nicht.
    MudokonEntry& entry = sMudokons.emplace(&mud, MudokonEntry{-1, sSpeechCount}).first->second;

#if NETPLAY_COOP
    // COOP: Task 8, im freien Modus hoert er nur den Sprecher in seiner Zelle.
    const bool heard = entry.mHeardSpeech != sSpeechCount && CoopHearsSpeech(mud, 1);
#else
    const bool heard = entry.mHeardSpeech != sSpeechCount
        && gMap_507BA8.Is_Point_In_Current_Camera_4449C0(mud.field_B2_lvl_number, mud.field_B0_path_number, mud.field_A8_xpos, mud.field_AC_ypos, 1);
#endif
    entry.mHeardSpeech = sSpeechCount;

    const bool refused = heard
        && MudokonRefusesSpeaker(entry.mOwnerSlot, sSpeakerSlot, CoopActiveSlotMask(), mud.field_144_flags.Get(Mudokon::e144_Bit9),
                                 mud.CoopIsWaiting(), pEventSystem_4FF954->field_10_last_event == GameSpeakEvents::eHello_9);
    if (refused)
    {
        // Als gehoert abhaken, damit sein Gehirn den Befehl des anderen Abe nicht ausfuehrt.
        mud.field_128 = pEventSystem_4FF954->field_18_last_event_index;
    }
    const s32 owner = MudokonOwnerAfterSpeech(entry.mOwnerSlot, sSpeakerSlot, heard && !refused);
    if (owner != entry.mOwnerSlot)
    {
        entry.mOwnerSlot = owner;
    }

    Abe* pNearest = CoopNearestHeroTo(mud.field_A8_xpos, mud.field_AC_ypos);
#if NETPLAY_COOP
    // COOP: Task 8, ohne Besitzer im freien Modus zuerst der lebende Abe in seiner Zelle. Lebt einer, liefert
    // CoopAiTargetHero einen lebenden; sonst bleibt es bei nullptr wie bisher.
    if (CoopFreeRoam() && pNearest)
    {
        pNearest = CoopAiTargetHero(mud.field_A8_xpos, mud.field_AC_ypos);
    }
#endif
    const s32 nearestSlot = pNearest ? Coop().mPlayers.SlotOf(pNearest) : -1;
    const s32 slot = MudokonEffectiveSlot(owner, nearestSlot, CoopActiveSlotMask());
    Abe* pHero = slot >= 0 ? Coop().mPlayers.HeroAt(static_cast<u32>(slot)) : nullptr;
    return pHero ? pHero : sActiveHero_507678;
}

#if NETPLAY_COOP
s16 CoopHearsSpeech(const BaseAnimatedWithPhysicsGameObject& listener, s16 width)
{
    const Abe* pSpeaker = (CoopFreeRoam() && sSpeakerSlot >= 0) ? Coop().mPlayers.HeroAt(static_cast<u32>(sSpeakerSlot)) : nullptr;
    if (pSpeaker)
    {
        return CoopInCameraOf(pSpeaker->field_A8_xpos, pSpeaker->field_AC_ypos, listener.field_B2_lvl_number, listener.field_B0_path_number, listener.field_A8_xpos, listener.field_AC_ypos, width);
    }
    return CoopInActiveCamera(listener.field_B2_lvl_number, listener.field_B0_path_number, listener.field_A8_xpos, listener.field_AC_ypos, width);
}

bool CoopObjHearsSpeech(BaseAnimatedWithPhysicsGameObject& listener)
{
    const Abe* pSpeaker = (CoopFreeRoam() && sSpeakerSlot >= 0) ? Coop().mPlayers.HeroAt(static_cast<u32>(sSpeakerSlot)) : nullptr;
    if (pSpeaker)
    {
        return CoopObjInCameraOf(pSpeaker->field_A8_xpos, pSpeaker->field_AC_ypos, listener);
    }
    return CoopObjInActiveCamera(listener);
}
#endif

void CoopForgetMudokon(const BaseGameObject* pMud)
{
    sMudokons.erase(pMud);
}

#if NETPLAY_COOP
// COOP: Der Sprung ins Portal wird abgebrochen, sonst bliebe der Abe unsichtbar und der Zeiger haenge nach dem Abbau
// des Portals. Die Bewegung setzt der Aufrufer.
static void CoopLeavePortal(Abe& hero)
{
    hero.field_1A0_portal = nullptr;
    hero.field_19E_portal_sub_state = PortalSubStates::eJumpingInsidePortal_0;
    hero.field_10_anim.field_4_flags.Set(AnimFlags::eBit3_Render);
    // IntoBirdPortal hat ihn in die Ebene des Portals gelegt.
    hero.field_10_anim.field_C_layer = hero.field_BC_sprite_scale == FP_FromInteger(1) ? Layer::eLayer_AbeMenu_32 : Layer::eLayer_AbeMenu_Half_13;
}

void CoopOnPortalGone(const BirdPortal* pPortal)
{
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        Abe* pHero = Coop().mPlayers.HeroAt(slot);
        if (pHero && pHero->field_1A0_portal == pPortal)
        {
            CoopLeavePortal(*pHero);
            pHero->field_FC_current_motion = eAbeMotions::Motion_3_Fall_42E7F0;
            pHero->field_2A8_flags.Set(Flags_2A8::e2A8_Bit8_bLandSoft);
        }
    }
}

// COOP: alle Helden aus pullMask neben den Anker setzen.
static void CoopPlaceBeside(s32 anchorSlot, u32 pullMask)
{
    const Abe* pAnchor = Coop().mPlayers.HeroAt(static_cast<u32>(anchorSlot));
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        Abe* pHero = Coop().mPlayers.HeroAt(slot);
        // Wer auf dem Elum reitet oder etwas besitzt, wird nicht versetzt: sein Ziel ist nicht der Held selbst.
        if (!(pullMask & (1u << slot)) || CoopControlled(slot) != static_cast<BaseAliveGameObject*>(pHero))
        {
            continue;
        }
        CoopDropHeldThrowable(*pHero); // COOP: die Zielbewegung wird durch den Fall ersetzt
        LOG_INFO("COOPDIAG PullAlong slot " << slot << " zu anker " << anchorSlot << " x " << FP_GetExponent(pAnchor->field_A8_xpos) << " y " << FP_GetExponent(pAnchor->field_AC_ypos));
        pHero->field_A8_xpos = pAnchor->field_A8_xpos + FP_FromInteger((slot > static_cast<u32>(anchorSlot)) ? kSecondHeroOffsetX : -kSecondHeroOffsetX);
        pHero->field_AC_ypos = pAnchor->field_AC_ypos - FP_FromInteger(5);
        pHero->field_E8_LastLineYPos = pHero->field_AC_ypos;
        pHero->field_B4_velx = FP_FromInteger(0);
        pHero->field_B8_vely = FP_FromInteger(0);
        pHero->field_B0_path_number = pAnchor->field_B0_path_number;
        pHero->field_B2_lvl_number = pAnchor->field_B2_lvl_number;
        pHero->field_F4_pLine = nullptr; // faellt auf die Linie darunter, wie beim Spawn
        if (pHero->field_1A0_portal)
        {
            CoopLeavePortal(*pHero); // COOP: steckt selbst im Portal
        }
        pHero->field_FC_current_motion = eAbeMotions::Motion_3_Fall_42E7F0;
        pHero->field_2A8_flags.Set(Flags_2A8::e2A8_Bit8_bLandSoft);
        CoopSetBorderIntent(slot, 0);
    }
}

void CoopBringPartnerTo(const Abe& leader)
{
    const s32 leaderSlot = Coop().mPlayers.SlotOf(const_cast<Abe*>(&leader));
    if (leaderSlot >= 0)
    {
        CoopPlaceBeside(leaderSlot, CoopActiveSlotMask() & ~(1u << leaderSlot));
    }
}

static Abe* CoopHeroOfSlotOrActive(s32 slot)
{
    const bool alive = slot >= 0 && (CoopActiveSlotMask() & (1u << slot)) != 0;
    return alive ? Coop().mPlayers.HeroAt(static_cast<u32>(slot)) : sActiveHero_507678;
}

void CoopSetPortalHero(const Abe* hero)
{
    sPortalHeroSlot = Coop().mPlayers.SlotOf(const_cast<Abe*>(hero));
}

Abe* CoopPortalHero()
{
    return CoopHeroOfSlotOrActive(sPortalHeroSlot);
}

void CoopSetShrykullHero(const BaseGameObject* pShrykull, const Abe* hero)
{
    sShrykullHeroSlots[pShrykull] = Coop().mPlayers.SlotOf(const_cast<Abe*>(hero));
}

static s32 CoopShrykullSlot(const BaseGameObject* pShrykull)
{
    const auto it = sShrykullHeroSlots.find(pShrykull);
    return it != sShrykullHeroSlots.end() ? it->second : -1;
}

Abe* CoopShrykullHero(const BaseGameObject* pShrykull)
{
    return CoopHeroOfSlotOrActive(CoopShrykullSlot(pShrykull));
}

Abe* CoopRememberedShrykullHero(const BaseGameObject* pShrykull)
{
    const s32 slot = CoopShrykullSlot(pShrykull);
    return slot >= 0 ? Coop().mPlayers.HeroAt(static_cast<u32>(slot)) : nullptr;
}

void CoopForgetShrykull(const BaseGameObject* pShrykull)
{
    sShrykullHeroSlots.erase(pShrykull);
}

Abe* CoopChantingHero()
{
    if (sActiveHero_507678 && sActiveHero_507678->field_FC_current_motion == eAbeMotions::Motion_150_Chant_42FD50)
    {
        return sActiveHero_507678;
    }
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        Abe* pHero = Coop().mPlayers.HeroAt(slot);
        if (pHero && pHero->field_FC_current_motion == eAbeMotions::Motion_150_Chant_42FD50)
        {
            return pHero;
        }
    }
    return sActiveHero_507678;
}

void CoopPullHeroesAlong()
{
    const u32 activeMask = CoopActiveSlotMask();
    u32 inCamMask = 0;
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        const Abe* pHero = Coop().mPlayers.HeroAt(slot);
        if (pHero && gMap_507BA8.Is_Point_In_Current_Camera_4449C0(static_cast<s32>(pHero->field_B2_lvl_number), pHero->field_B0_path_number, pHero->field_A8_xpos, pHero->field_AC_ypos, 0))
        {
            inCamMask |= (1u << slot);
        }
    }

    const PullAlongDecision decision = DecidePullAlong(inCamMask, activeMask);
    if (decision.anchorSlot < 0 || decision.pullMask == 0)
    {
        return;
    }

    CoopPlaceBeside(decision.anchorSlot, decision.pullMask);
}
#endif

#if NETPLAY_COOP
RespawnPlan CoopRespawnPlanFor(const Abe& self, const Abe** ppPartner)
{
    *ppPartner = nullptr;
    const s32 selfSlot = Coop().mPlayers.SlotOf(const_cast<Abe*>(&self));
    if (selfSlot < 0)
    {
        return RespawnPlan::eReload;
    }
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        const Abe* pHero = Coop().mPlayers.HeroAt(slot);
        if (!pHero || static_cast<s32>(slot) == selfSlot || pHero->field_6_flags.Get(BaseGameObject::eDead_Bit3))
        {
            continue;
        }
        *ppPartner = pHero;
        const bool respawning = pHero->field_FC_current_motion == eAbeMotions::Motion_61_Respawn_42CD20;
        // Der Neustart laeuft in Schritt 0 (field_114_gnFrame wird danach auf 1 gesetzt): ab 1 hat der Partner ihn ausgefuehrt.
        const bool pastReload = respawning && pHero->field_114_gnFrame >= 1;
        const bool alive = pHero->field_100_health > FP_FromInteger(0);
        return DecideRespawn(true, respawning, pastReload, alive, CoopFreeRoam());
    }
    return RespawnPlan::eReload;
}

bool CoopDeathResetsWorld(const Abe& self)
{
    const Abe* pPartner = nullptr;
    const RespawnPlan plan = CoopRespawnPlanFor(self, &pPartner);
    const s32 slot = Coop().mPlayers.SlotOf(const_cast<Abe*>(&self));
    const bool snapshot = slot >= 0 && static_cast<u32>(slot) < kMaxCoopPlayers && Coop().mSnapshots[slot].mValid;
    return DeathResetsWorld(plan, snapshot);
}

bool CoopRestoreOwnCheckpoint(u32 slot, Abe& hero)
{
    if (slot >= kMaxCoopPlayers)
    {
        return false;
    }
    const HeroSnapshot& s = Coop().mSnapshots[slot];
    const bool onActivePath = s.mSavedLevel == static_cast<s16>(gMap_507BA8.field_0_current_level) && s.mSavedPath == gMap_507BA8.field_2_current_path;
    if (!OwnCheckpointReachable(s.mValid, onActivePath))
    {
        LOG_INFO("COOPDIAG RespawnOwnCheckpoint slot " << slot << " nicht erreichbar gueltig " << static_cast<s32>(s.mValid) << " pfad " << s.mSavedPath << " level " << s.mSavedLevel);
        return false;
    }
    const bool restored = CoopRestoreHeroSnapshot(slot, hero);
    LOG_INFO("COOPDIAG RespawnOwnCheckpoint slot " << slot << " x " << hero.field_138_zone_top_left.field_0_x << " y " << hero.field_138_zone_top_left.field_2_y << " kamera " << hero.field_140_saved_camera);
    return restored;
}

bool CoopRespawnPlaced(const Abe& hero)
{
    // Schritt 1 von Motion_61_Respawn_42CD20 setzt den Held an seinen Ort und schaltet field_114_gnFrame auf 2.
    return hero.field_FC_current_motion == eAbeMotions::Motion_61_Respawn_42CD20 && hero.field_114_gnFrame >= 2
        && !hero.field_6_flags.Get(BaseGameObject::eDead_Bit3);
}

static s32 CoopSlotDriving(const BaseAliveGameObject* pObj)
{
    if (!pObj)
    {
        return -1;
    }
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        if (static_cast<const BaseAliveGameObject*>(Coop().mPlayers.HeroAt(slot)) == pObj)
        {
            return static_cast<s32>(slot);
        }
    }
    return CoopRiderSlot(pObj);
}

void CoopNoteArrival(const BaseAliveGameObject* pTrigger)
{
    if (!CoopFreeRoam())
    {
        return;
    }
    Coop().mArrivalPending = true;
    // Nur der Bildschirmrand (SetActiveCameraDelayed_444CA0) setzt field_18_pAliveObj; Tueren, Brunnen, Portale und
    // der Respawn (SetActiveCam_444660) lassen dort einen alten, evtl. laengst geloeschten Zeiger stehen.
    const bool sliceCam = gMap_507BA8.field_6_state == Map::CamChangeStates::eSliceCam_1;
    Coop().mArrivalSlot = sliceCam ? CoopSlotDriving(pTrigger) : -1;
    LOG_INFO("COOPDIAG ArrivalNoted slot " << Coop().mArrivalSlot << " frame " << gnFrameCount_507670);
}

// Koerper, mit dem ein Slot unterwegs ist: der gerittene Elum, sonst der Held (wie CoopCameraFallback).
static const BaseAliveGameObject* CoopArrivalBody(u32 slot)
{
    const Abe* pHero = Coop().mPlayers.HeroAt(slot);
    if (pHero && gElum_507680 && CoopControlled(slot) == static_cast<BaseAliveGameObject*>(gElum_507680))
    {
        return gElum_507680;
    }
    return pHero;
}

// Anker der Ankunft (SelectArrivalAnchor): der lebende Slot, der im aktiven Pfad in der neuen Kamerazelle steht,
// bevorzugt der Ausloeser am Bildschirmrand. -1: niemand dort.
static s32 CoopArrivalAnchorSlot()
{
    const CameraCell camera = CoopCurrentCameraCell();
    u32 inCameraMask = 0;
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        const BaseAliveGameObject* pBody = CoopArrivalBody(slot);
        if (pBody && CoopOnActivePath(*pBody) && SameCameraCell(CoopCellOf(*pBody), camera))
        {
            inCameraMask |= (1u << slot);
        }
    }
    return SelectArrivalAnchor(CoopActiveSlotMask(), Coop().mArrivalSlot, inCameraMask);
}

void CoopSettleArrival()
{
    if (!Coop().mArrivalPending)
    {
        return;
    }
    if (!CoopFreeRoam())
    {
        Coop().mArrivalPending = false;
        return;
    }
    // COOP: Task 11 - solange der Reisende durch Tuer, Brunnen oder Portal noch nicht abgesetzt ist, stehen er und die
    // wartenden Mitreisenden auf Koordinaten des alten Pfades; kein Anker (task-9-rereview, Minor 2).
    if (CoopTravelPending())
    {
        return;
    }
    const s32 anchorSlot = CoopArrivalAnchorSlot();
    const BaseAliveGameObject* pBody = anchorSlot >= 0 ? CoopArrivalBody(static_cast<u32>(anchorSlot)) : nullptr;
    if (ArrivalCheckpointReady(true, pBody != nullptr, pBody && CoopOnActivePath(*pBody), pBody && pBody->field_F4_pLine != nullptr,
                               gMap_507BA8.field_6_state == Map::CamChangeStates::eInactive_0))
    {
        CoopSetCheckpointsOnArrival();
    }
}

// Ein Held mitten im Respawn hat Ziel (Schritt 0) bzw. Ort (Schritt 1) schon aus dem alten Speicherpunkt; der
// Pfadwechsel hat ihm danach den neuen Pfad gegeben (vScreenChanged_422640). Auf den Ankunftspunkt umsetzen, wie
// Motion_61_Respawn_42CD20 es aus dem Schnappschuss taete.
static void CoopReplaceRespawningHero(Abe& hero, const HeroSnapshot& s)
{
    if (hero.field_FC_current_motion != eAbeMotions::Motion_61_Respawn_42CD20 || hero.field_114_gnFrame < 1)
    {
        return; // vor Schritt 0: der liest den neuen Schnappschuss selbst
    }
    hero.field_138_zone_top_left.field_0_x = s.mZoneTopLeftX;
    hero.field_138_zone_top_left.field_2_y = s.mZoneTopLeftY;
    hero.field_13C_zone_bottom_right.field_0_x = s.mZoneBottomRightX;
    hero.field_13C_zone_bottom_right.field_2_y = s.mZoneBottomRightY;
    hero.field_140_saved_camera = s.mSavedCamera;
    hero.field_142_saved_path = s.mSavedPath;
    hero.field_144_saved_level = static_cast<LevelIds>(s.mSavedLevel);
    hero.field_BC_sprite_scale = FP_FromRaw(s.mSpriteScale);
    if (hero.field_114_gnFrame >= 2)
    {
        // Schritt 1 ist schon gelaufen: dessen Platzierung wiederholen.
        hero.field_B2_lvl_number = hero.field_144_saved_level;
        hero.field_B0_path_number = hero.field_142_saved_path;
        hero.field_A8_xpos = FP_FromInteger(hero.field_138_zone_top_left.field_0_x);
        hero.field_AC_ypos = FP_FromInteger(hero.field_138_zone_top_left.field_2_y) + hero.field_BC_sprite_scale * FP_FromInteger(30);
        hero.field_E8_LastLineYPos = hero.field_AC_ypos;
        if (hero.field_BC_sprite_scale == FP_FromDouble(0.5))
        {
            hero.field_10_anim.field_C_layer = Layer::eLayer_AbeMenu_Half_13;
            hero.field_C6_scale = 0;
        }
        else
        {
            hero.field_10_anim.field_C_layer = Layer::eLayer_AbeMenu_32;
            hero.field_C6_scale = 1;
        }
    }
    LOG_INFO("COOPDIAG ArrivalReplacesRespawn slot " << Coop().mPlayers.SlotOf(&hero) << " schritt " << hero.field_114_gnFrame
             << " x " << s.mZoneTopLeftX << " y " << s.mZoneTopLeftY);
}

void CoopSetCheckpointsOnArrival()
{
    Coop().mArrivalPending = false;
    const s32 anchorSlot = CoopArrivalAnchorSlot();
    Coop().mArrivalSlot = -1;
    const BaseAliveGameObject* pAnchor = anchorSlot >= 0 ? CoopArrivalBody(static_cast<u32>(anchorSlot)) : nullptr;
    if (!pAnchor)
    {
        LOG_INFO("COOPDIAG CheckpointsOnArrival kein Anker frame " << gnFrameCount_507670);
        return;
    }

    const CameraCell cell = CoopCellOf(*pAnchor);
    const s32 cellCamera = CoopCameraNumberAt(cell);
    const s16 camera = cellCamera >= 0 ? static_cast<s16>(cellCamera) : gMap_507BA8.field_4_current_camera;
    // Motion_61_Respawn_42CD20 Schritt 1 setzt ypos = zone.y + scale * 30; also hier um 30 * scale zurueckrechnen.
    const s16 zoneX = static_cast<s16>(FP_GetExponent(pAnchor->field_A8_xpos));
    const s16 zoneY = static_cast<s16>(FP_GetExponent(pAnchor->field_AC_ypos - (pAnchor->field_BC_sprite_scale * FP_FromInteger(30))));

    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        Abe* pHero = Coop().mPlayers.HeroAt(slot);
        if (!pHero)
        {
            continue;
        }
        CoopSaveHeroSnapshot(slot, *pHero); // eigene Werte (Steine, Bewegung), Ort und Karte vom Anker
        HeroSnapshot& s = Coop().mSnapshots[slot];
        s.mXPos = pAnchor->field_A8_xpos.fpValue;
        s.mYPos = pAnchor->field_AC_ypos.fpValue;
        s.mVelX = 0;
        s.mVelY = 0;
        s.mSpriteScale = pAnchor->field_BC_sprite_scale.fpValue;
        s.mLastLineYPos = pAnchor->field_AC_ypos.fpValue;
        s.mZoneTopLeftX = zoneX;
        s.mZoneTopLeftY = zoneY;
        s.mZoneBottomRightX = zoneX;
        s.mZoneBottomRightY = zoneY;
        s.mSavedCamera = camera;
        s.mSavedPath = gMap_507BA8.field_2_current_path;
        s.mSavedLevel = static_cast<s16>(gMap_507BA8.field_0_current_level);
        s.mValid = true;
        CoopReplaceRespawningHero(*pHero, s);
    }
    LOG_INFO("COOPDIAG CheckpointsOnArrival anker " << anchorSlot << " x " << zoneX << " y " << zoneY
             << " kamera " << camera << " pfad " << gMap_507BA8.field_2_current_path << " level " << static_cast<s32>(gMap_507BA8.field_0_current_level)
             << " frame " << gnFrameCount_507670);
}

void CoopPrepareRespawnBeside(Abe& hero, const Abe& partner)
{
    const s32 heroSlot = Coop().mPlayers.SlotOf(&hero);
    const s32 partnerSlot = Coop().mPlayers.SlotOf(const_cast<Abe*>(&partner));
    const s32 side = heroSlot > partnerSlot ? 1 : -1; // Slot 1 rechts, Slot 0 links vom Partner

    hero.field_140_saved_camera = gMap_507BA8.field_4_current_camera;
    hero.field_142_saved_path = gMap_507BA8.field_2_current_path;
    hero.field_144_saved_level = gMap_507BA8.field_0_current_level;
    hero.field_BC_sprite_scale = partner.field_BC_sprite_scale;
    // Schritt 1 setzt ypos = zone.y + scale * 30; also hier um 30 * scale zurueckrechnen
    hero.field_138_zone_top_left.field_0_x = static_cast<s16>(FP_GetExponent(partner.field_A8_xpos) + (side * kSecondHeroOffsetX));
    hero.field_138_zone_top_left.field_2_y = static_cast<s16>(FP_GetExponent(partner.field_AC_ypos - (partner.field_BC_sprite_scale * FP_FromInteger(30))));
    hero.field_2A8_flags.Set(Flags_2A8::e2A8_eBit16_AbeSpawnDir, partner.field_10_anim.field_4_flags.Get(AnimFlags::eBit5_FlipX));
    LOG_INFO("COOPDIAG RespawnBeside slot " << heroSlot << " neben slot " << partnerSlot << " x " << hero.field_138_zone_top_left.field_0_x << " y " << hero.field_138_zone_top_left.field_2_y);
}
#endif

BaseAliveGameObject* CoopPossessedBy(const Abe* hero)
{
    const s32 slot = Coop().mPlayers.SlotOf(const_cast<Abe*>(hero));
    if (slot < 0)
    {
        return nullptr;
    }
    BaseAliveGameObject* pStored = CoopControlled(static_cast<u32>(slot));
    if (pStored && pStored != hero && pStored->field_10A_flags.Get(Flags_10A::e10A_Bit2_bPossesed))
    {
        return pStored;
    }
    if (sActiveHero_507678 == hero)
    {
        BaseAliveGameObject* pGlobal = sControlledCharacter_50767C;
        if (pGlobal && pGlobal != hero && pGlobal->field_10A_flags.Get(Flags_10A::e10A_Bit2_bPossesed))
        {
            return pGlobal;
        }
    }
    return nullptr;
}

bool CoopIsHero(const BaseGameObject* pObj)
{
    if (!pObj)
    {
        return false;
    }
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        if (static_cast<const BaseGameObject*>(Coop().mPlayers.HeroAt(slot)) == pObj)
        {
            return true;
        }
    }
    return false;
}

void CoopSetBorderIntent(u32 slot, s32 dir)
{
    if (slot < kMaxCoopPlayers)
    {
        Coop().mBorderIntent[slot] = dir;
    }
}

s32 CoopBorderIntent(u32 slot)
{
    return slot < kMaxCoopPlayers ? Coop().mBorderIntent[slot] : 0;
}

CoopHeroTintScope::CoopHeroTintScope(Abe& abe)
    : mAbe(abe)
    , mR(abe.field_C0_r)
    , mG(abe.field_C2_g)
    , mB(abe.field_C4_b)
{
    if (Coop().mPlayers.SlotOf(&abe) == kSecondHeroSlot)
    {
        // Rot bleibt, Gruen und Blau werden halbiert: Abe 2 wirkt rot.
        mAbe.field_C2_g = static_cast<s16>(mG / 2);
        mAbe.field_C4_b = static_cast<s16>(mB / 2);
        mApplied = true;
    }
}

CoopHeroTintScope::~CoopHeroTintScope()
{
    if (mApplied)
    {
        mAbe.field_C0_r = mR;
        mAbe.field_C2_g = mG;
        mAbe.field_C4_b = mB;
    }
}

void CoopSaveHeroSnapshot(u32 slot, const Abe& hero)
{
    if (slot >= kMaxCoopPlayers)
    {
        return;
    }

    HeroSnapshot& s = Coop().mSnapshots[slot];
    s.mXPos = hero.field_A8_xpos.fpValue;
    s.mYPos = hero.field_AC_ypos.fpValue;
    s.mVelX = hero.field_B4_velx.fpValue;
    s.mVelY = hero.field_B8_vely.fpValue;
    s.mSpriteScale = hero.field_BC_sprite_scale.fpValue;
    s.mLastLineYPos = hero.field_E8_LastLineYPos.fpValue;
    s.mHealth = hero.field_100_health.fpValue;
    s.mCurrentMotion = hero.field_FC_current_motion;
    s.mNextMotion = hero.field_FE_next_motion;
    s.mPreviousMotion = hero.field_E4_previous_motion;
    s.mShot = hero.field_106_shot;
    s.mThrowableCount = hero.field_19C_throwable_count;
    s.mZoneTopLeftX = hero.field_138_zone_top_left.field_0_x;
    s.mZoneTopLeftY = hero.field_138_zone_top_left.field_2_y;
    s.mZoneBottomRightX = hero.field_13C_zone_bottom_right.field_0_x;
    s.mZoneBottomRightY = hero.field_13C_zone_bottom_right.field_2_y;
    s.mSavedCamera = hero.field_140_saved_camera;
    s.mSavedPath = hero.field_142_saved_path;
    s.mSavedLevel = static_cast<s16>(hero.field_144_saved_level);
    s.mValid = true;
}

bool CoopRestoreHeroSnapshot(u32 slot, Abe& hero)
{
    if (slot >= kMaxCoopPlayers || !Coop().mSnapshots[slot].mValid)
    {
        return false;
    }

    const HeroSnapshot& s = Coop().mSnapshots[slot];
    hero.field_A8_xpos = FP_FromRaw(s.mXPos);
    hero.field_AC_ypos = FP_FromRaw(s.mYPos);
    hero.field_B4_velx = FP_FromRaw(s.mVelX);
    hero.field_B8_vely = FP_FromRaw(s.mVelY);
    hero.field_BC_sprite_scale = FP_FromRaw(s.mSpriteScale);
    hero.field_E8_LastLineYPos = FP_FromRaw(s.mLastLineYPos);
    hero.field_FC_current_motion = s.mCurrentMotion;
    hero.field_FE_next_motion = s.mNextMotion;
    hero.field_E4_previous_motion = s.mPreviousMotion;
    hero.field_19C_throwable_count = s.mThrowableCount;
    hero.field_138_zone_top_left.field_0_x = s.mZoneTopLeftX;
    hero.field_138_zone_top_left.field_2_y = s.mZoneTopLeftY;
    hero.field_13C_zone_bottom_right.field_0_x = s.mZoneBottomRightX;
    hero.field_13C_zone_bottom_right.field_2_y = s.mZoneBottomRightY;
    hero.field_140_saved_camera = s.mSavedCamera;
    hero.field_142_saved_path = s.mSavedPath;
    hero.field_144_saved_level = static_cast<LevelIds>(s.mSavedLevel);

    // Heldenlokale Respawn-Ruecksetzungen aus LoadFromMemory_459970, die nicht aus den Spielstanddaten
    // kommen (health/shot werden deshalb nicht aus dem Schnappschuss gelesen). Bewusst NICHT:
    // sControlledCharacter_50767C (Kamerabesitz) und der Weltzustand (Mudokon-Zaehler u. a.).
    hero.field_100_health = FP_FromInteger(1);
    hero.field_11C_regen_health_timer = gnFrameCount_507670;
    hero.field_106_shot = 0;
    hero.field_2A8_flags.Clear(Flags_2A8::e2A8_Bit6_bShrivel);
    hero.field_10_anim.field_4_flags.Clear(AnimFlags::eBit3_Render);
    return true;
}

bool CoopTryAcquire(ExclusiveLock& lock, const Abe* hero)
{
    const s32 slot = Coop().mPlayers.SlotOf(const_cast<Abe*>(hero));
    if (slot < 0)
    {
        return true;
    }
    return lock.TryAcquire(static_cast<u32>(slot));
}

void CoopRelease(ExclusiveLock& lock, const Abe* hero)
{
    const s32 slot = Coop().mPlayers.SlotOf(const_cast<Abe*>(hero));
    if (slot >= 0)
    {
        lock.Release(static_cast<u32>(slot));
    }
}

void CoopOnHeroGone(u32 slot)
{
    if (Coop().mElum.IsHeldBy(slot))
    {
        Coop().mElum.ForceRelease();
    }
    // COOP: Mit den Sperren geht auch der gesteuerte Charakter an den eigenen Abe zurueck, sonst
    // zeigt die Slotablage nach dem Tod weiter auf das besessene Objekt bzw. den Elum - und
    // Abe::ToLeftRightMovement_422AA0 liesse diesen Spieler nach dem Respawn nicht mehr laufen.
    // Beim Zerstoeren des Helden setzt die Aufrufstelle danach auf nullptr; sie laeuft nach hier.
    CoopControlled(slot) = Coop().mPlayers.HeroAt(slot);
}

} // namespace AO
