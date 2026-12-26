#include "stdafx_ao.h"
// COOP: Abfrage beim Abschnittswechsel im Spiel, siehe CoopTravel.hpp.
#include "CoopTravel.hpp"

#include <cstring>

#include "logger.hpp"
#include "Abe.hpp"
#include "Elum.hpp"
#include "Map.hpp"
#include "Game.hpp"
#include "Font.hpp"
#include "Grid.hpp"
#include "Shadow.hpp"
#include "BirdPortal.hpp"
#include "BaseGameObject.hpp"
#include "CoopState.hpp"
#include "CoopNetplay.hpp"
#include "SaveGame.hpp"
#include "LiftPoint.hpp"
#include "MusicController.hpp"
#include "PullRingRope.hpp"
#include "OrbWhirlWind.hpp"
#include "CircularFade.hpp"
#include "DeathFadeOut.hpp"
#include "../AliveLibCommon/Netplay/WorldResetPrompt.hpp"
#include "../AliveLibAE/Renderer/IRenderer.hpp"

namespace AO {

ALIVE_VAR_EXTERN(SaveData, gSaveBuffer_505668);
ALIVE_VAR_EXTERN(s16, sKilledMudokons_5076BC);

namespace {

// Simulationszustand (auf beiden PCs gleich, nur aus Spielzustand und Lockstep-Eingaben).
struct TravelState final
{
    TravelSlotState mSlots[kTravelSlots] = {};
    // Ausgang, den der Slot zuletzt gemeldet hat (CoopTravelGate), mit gnFrameCount_507670 des Frames. Rand und Portal
    // bleiben danach ueber die Position offen, solange er dort steht; Tuer und Brunnen fragen jedes Frame selbst.
    TravelExit mHeld[kTravelSlots] = {};
    u32 mHeldFrame[kTravelSlots] = {};
    bool mHeldValid[kTravelSlots] = {};
    // Zustimmung: der Ausgang laesst den Slot beim naechsten Mal durch (verfaellt nach kGrantFrames).
    bool mGrant[kTravelSlots] = {};
    TravelExit mGrantExit[kTravelSlots] = {};
    u32 mGrantFrame[kTravelSlots] = {};
    // Abgelehnt bzw. selbst abgebrochen: Tuer bzw. Brunnen lassen ihn heraus.
    bool mBackOut[kTravelSlots] = {};
    // Frame der letzten Ablehnung (Text beim Anfragenden).
    bool mDeclined[kTravelSlots] = {};
    u32 mDeclinedFrame[kTravelSlots] = {};
    // Antworten, die in Takten ohne Simulationsframe kamen (Bildwechsel-Effekt), bis zum naechsten Schritt gemerkt.
    bool mLatchYes[kTravelSlots] = {};
    bool mLatchNo[kTravelSlots] = {};
    // Laufende Reise: Slot des Reisenden, Art, Frame der Zustimmung; Maske der unsichtbar wartenden Mitreisenden.
    s32 mPendingSlot = -1;
    TravelExitKind mPendingKind = TravelExitKind::eNone;
    u32 mPendingFrame = 0;
    TravelExit mPendingExit = {};
    u32 mParkedMask = 0;
    // Abfrage nach einem toten Mudokon; mReloading: der Spielstand laedt, Slot 1 wartet unsichtbar.
    BothDeadState mBothDead{};
    WorldResetState mReset = {};
    bool mReloading = false;
    // Ohne Ausloeser Herausgeholte warten auf die Rueckkehr in den Pfad des Ankers (Handstein-Vorschau).
    bool mHomeValid = false;
    s16 mHomeLevel = 0;
    s16 mHomePath = 0;
    s32 mHomeAnchor = -1;
    u32 mHomeFrame = 0;
    // Abschluss-Review B-I1: Teilmenge von mParkedMask, die waehrend einer Handstein-Vorschau an ihrem eigenen Ort wartet
    // (frei gelaufen, nicht aus einem Ausgang geholt); bei der Rueckkehr dort freigeben, nicht neben den Anker.
    u32 mInPlaceMask = 0;
    // Abschluss-Review B-I1: Kamera-Anforderung eines Handsteins in diesem Frame (gnFrameCount_507670) und sein Slot.
    bool mHandstoneValid = false;
    u32 mHandstoneFrame = 0;
    s32 mHandstoneReader = -1;
    // Abschluss-Review B-I3: Tuer-Anforderung dieses Frames (Nummer der Zieltuer).
    bool mDoorReqValid = false;
    u32 mDoorReqFrame = 0;
    s16 mDoorReqId = -1;
    // Letzter Frame, in dem CoopStepTravelPrompts gerechnet hat.
    bool mStepped = false;
    u32 mLastStepFrame = 0;
};

TravelState sTravel;

// Dauer des Textes "noch nicht so weit" in Frames.
constexpr u32 kDeclinedTextFrames = 120;
// Laenger dauert keine Reise; danach wird eine verwaiste Reise aufgeloest (der Reisende ist z. B. unterwegs gestorben).
constexpr u32 kPendingTimeoutFrames = 600;
// Eine Zustimmung, die der Anfragende nicht nutzt (z. B. nicht wieder ins Portal springt), verfaellt.
constexpr u32 kGrantFrames = 120;
// So weit (in Gitterfeldern) darf der Anfragende vom Portal weg stehen, ohne dass die Frage verschwindet.
constexpr s32 kPortalKeepGrid = 5;
// Abe 2 steht um diesen Versatz neben Abe 1 (wie CoopState.cpp).
constexpr s32 kBesideOffsetX = 24;

const char* KindName(TravelExitKind kind)
{
    switch (kind)
    {
        case TravelExitKind::eEdge:
            return "rand";
        case TravelExitKind::eDoor:
            return "tuer";
        case TravelExitKind::eWell:
            return "brunnen";
        case TravelExitKind::ePortal:
            return "portal";
        default:
            return "keiner";
    }
}

// Koerper, mit dem ein Slot unterwegs ist: der gerittene Elum, sonst der Held.
BaseAliveGameObject* SlotBody(u32 slot)
{
    Abe* pHero = Coop().mPlayers.HeroAt(slot);
    if (pHero && gElum_507680 && CoopControlled(slot) == static_cast<BaseAliveGameObject*>(gElum_507680))
    {
        return gElum_507680;
    }
    return pHero;
}

// Slot, der body faehrt: der Held selbst oder der Reiter des Elum. Besessene Gegner zaehlen nicht (ihr Pfadwechsel
// laeuft wie bisher, CoopStrangerChangesPath).
s32 SlotOfBody(const BaseAliveGameObject* pBody)
{
    if (!pBody)
    {
        return -1;
    }
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        Abe* pHero = Coop().mPlayers.HeroAt(slot);
        if (!pHero)
        {
            continue;
        }
        if (static_cast<const BaseAliveGameObject*>(pHero) == pBody)
        {
            return static_cast<s32>(slot);
        }
        if (gElum_507680 && pBody == static_cast<const BaseAliveGameObject*>(gElum_507680) && CoopControlled(slot) == static_cast<BaseAliveGameObject*>(gElum_507680))
        {
            return static_cast<s32>(slot);
        }
    }
    return -1;
}

bool DestOnActivePath(const TravelExit& exit)
{
    return exit.mLevel == static_cast<s16>(gMap_507BA8.field_0_current_level) && exit.mPath == gMap_507BA8.field_2_current_path;
}

// Lebt, ist aktiv und steuert sich selbst (reitet nicht, besitzt nichts).
bool SelfControlled(u32 slot)
{
    Abe* pHero = Coop().mPlayers.HeroAt(slot);
    return pHero && (CoopActiveSlotMask() & (1u << slot)) != 0 && CoopControlled(slot) == static_cast<BaseAliveGameObject*>(pHero);
}

// Unsichtbar oder im Portal wartende Helden wieder normal machen (sichtbar, Schatten, Ebene, kein Portal). Liest den
// Portalzeiger nicht: das Portal kann beim Pfadwechsel schon geloescht sein (BirdPortal::VScreenChanged_4538E0).
void ResetTransit(Abe& hero)
{
    if (hero.field_1A0_portal)
    {
        hero.field_1A0_portal = nullptr;
        hero.field_19E_portal_sub_state = PortalSubStates::eJumpingInsidePortal_0;
    }
    hero.field_10_anim.field_4_flags.Set(AnimFlags::eBit3_Render);
    hero.field_10_anim.field_C_layer = hero.field_BC_sprite_scale == FP_FromInteger(1) ? Layer::eLayer_AbeMenu_32 : Layer::eLayer_AbeMenu_Half_13;
    if (hero.field_D0_pShadow)
    {
        hero.field_D0_pShadow->field_14_flags.Set(Shadow::eBit2_Enabled);
    }
}

// Wartet der Held in einem Ausgang, dessen TLV bzw. Portal einen fremden Pfadwechsel nicht uebersteht?
bool WaitingInExit(const Abe& hero)
{
    if (hero.field_FC_current_motion == eAbeMotions::Motion_156_DoorEnter_42D370)
    {
        const AbeDoorStates s = hero.field_110_state.door;
        return s == AbeDoorStates::eWaitABit_2 || s == AbeDoorStates::eClearTlvIds_3 || s == AbeDoorStates::eSetNewActiveCamera_4;
    }
    if (hero.field_FC_current_motion == eAbeMotions::Motion_81_InsideWellExpress_431320)
    {
        return true;
    }
    return hero.field_1A0_portal != nullptr
        && (hero.field_19E_portal_sub_state == PortalSubStates::eJumpingInsidePortal_0 || hero.field_19E_portal_sub_state == PortalSubStates::eSetNewActiveCamera_1);
}

// Aus Tuer, Brunnen oder Portal holen und fallen lassen (die Linie des alten Pfades gibt es nicht mehr).
void ReleaseFromExit(Abe& hero)
{
    ResetTransit(hero);
    if (hero.field_FC_current_motion == eAbeMotions::Motion_156_DoorEnter_42D370)
    {
        hero.field_110_state.door = AbeDoorStates::eAbeComesIn_0;
    }
    hero.field_B4_velx = FP_FromInteger(0);
    hero.field_B8_vely = FP_FromInteger(0);
    hero.field_F4_pLine = nullptr;
    hero.field_FC_current_motion = eAbeMotions::Motion_3_Fall_42E7F0;
    hero.field_2A8_flags.Set(Flags_2A8::e2A8_Bit8_bLandSoft);
}

// Reitet der Slot den Elum (lebend, nicht im Sterben)?
bool RidesLiveElum(u32 slot)
{
    return gElum_507680 && Coop().mPlayers.HeroAt(slot) && (CoopActiveSlotMask() & (1u << slot)) != 0
        && CoopControlled(slot) == static_cast<BaseAliveGameObject*>(gElum_507680) && !gElum_507680->field_6_flags.Get(BaseGameObject::eDead_Bit3);
}

// Abschluss-Review B-I2: den gerittenen Elum samt Reiter neben den Anker setzen (Pfadwechsel im selben Level, den der Elum
// uebersteht). Elum::vScreenChange_411340 hat schon field_F4_pLine geloescht und eChangedPathMounted_Bit7 gesetzt; sein
// naechstes Update sucht damit die Linie unter sich (Elum.cpp:3664) und setzt den Reiter auf seine Position.
void CarryElumBeside(u32 slot, const BaseAliveGameObject& anchor, u32 travellerSlot)
{
    Elum* pElum = gElum_507680;
    Abe* pHero = Coop().mPlayers.HeroAt(slot);
    pElum->field_A8_xpos = anchor.field_A8_xpos + FP_FromInteger(slot > travellerSlot ? kBesideOffsetX : -kBesideOffsetX);
    pElum->field_AC_ypos = anchor.field_AC_ypos - FP_FromInteger(5);
    pElum->field_E8_LastLineYPos = pElum->field_AC_ypos;
    pElum->field_B4_velx = FP_FromInteger(0);
    pElum->field_B8_vely = FP_FromInteger(0);
    pElum->field_B0_path_number = gMap_507BA8.field_2_current_path;
    pElum->field_B2_lvl_number = gMap_507BA8.field_0_current_level;
    pElum->field_F4_pLine = nullptr;
    pElum->field_170_flags.Clear(Elum::Flags_170::eChangedPathNotMounted_Bit5); // kein ElumPathTrans-Sprung ueber den Reiter hinweg
    pElum->field_170_flags.Set(Elum::Flags_170::eChangedPathMounted_Bit7);
    pHero->field_A8_xpos = pElum->field_A8_xpos;
    pHero->field_AC_ypos = pElum->field_AC_ypos;
    pHero->field_B0_path_number = gMap_507BA8.field_2_current_path;
    pHero->field_B2_lvl_number = gMap_507BA8.field_0_current_level;
    LOG_INFO("COOPPROMPT ElumMitgenommen slot " << slot << " zu slot " << travellerSlot << " x " << FP_GetExponent(pElum->field_A8_xpos) << " y "
             << FP_GetExponent(pElum->field_AC_ypos) << " pfad " << gMap_507BA8.field_2_current_path << " frame " << gnFrameCount_507670);
}

// Die Helden aus mask (lebend, selbst gesteuert, ohne den Reisenden) neben den Koerper des Reisenden setzen. Die Groesse
// kommt vom Reisenden (Handle_PathTransition_444DD0 skaliert im Coop-Build den Ausloeser, nicht Abe 1). Ein Elum-Reiter
// reist samt Elum mit (Abschluss-Review B-I2).
// Ein toter, sterbender oder respawnender Mitreisender kommt lebend mit: sonst bekaeme er den neuen Pfad, behielte die
// Koordinaten des alten und fiele ausserhalb der Karte.
void ReviveForArrival(Abe& hero, u32 slot)
{
    LOG_INFO("COOPPROMPT Wiederbelebt slot " << slot << " leben " << FP_GetExponent(hero.field_100_health * FP_FromInteger(100))
             << " bewegung " << hero.field_FC_current_motion << " x " << FP_GetExponent(hero.field_A8_xpos) << " y " << FP_GetExponent(hero.field_AC_ypos)
             << " frame " << gnFrameCount_507670);
    hero.field_100_health = FP_FromInteger(1);
    hero.field_106_shot = 0;
    hero.field_10A_flags.Clear(Flags_10A::e10A_Bit5_Electrocuted);
    hero.field_2A8_flags.Clear(Flags_2A8::e2A8_Bit6_bShrivel);
    const auto release = [](auto*& pObj)
    {
        if (pObj)
        {
            pObj->field_C_refCount--;
            pObj->field_6_flags.Set(BaseGameObject::eDead_Bit3);
            pObj = nullptr;
        }
    };
    release(hero.field_158_pDeathFadeout); // sonst bliebe sein Bild schwarz
    release(hero.field_164_pCircularFade);
}

void PlacePartnersBeside(u32 travellerSlot, u32 mask)
{
    const BaseAliveGameObject* pAnchor = SlotBody(travellerSlot);
    if (!pAnchor)
    {
        return;
    }
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        Abe* pHero = Coop().mPlayers.HeroAt(slot);
        if (slot != travellerSlot && (mask & (1u << slot)) && RidesLiveElum(slot) && static_cast<const BaseAliveGameObject*>(gElum_507680) != pAnchor)
        {
            CarryElumBeside(slot, *pAnchor, travellerSlot);
            continue;
        }
        // Nur wer etwas anderes steuert (besessener Gegner), bleibt stehen. Tote kommen mit.
        if (slot == travellerSlot || !(mask & (1u << slot)) || !pHero || CoopControlled(slot) != static_cast<BaseAliveGameObject*>(pHero))
        {
            continue;
        }
        if (!(CoopActiveSlotMask() & (1u << slot)))
        {
            ReviveForArrival(*pHero, slot);
        }
        CoopDropHeldThrowable(*pHero);
        if (pHero->field_FC_current_motion == eAbeMotions::Motion_156_DoorEnter_42D370)
        {
            pHero->field_110_state.door = AbeDoorStates::eAbeComesIn_0;
        }
        pHero->field_A8_xpos = pAnchor->field_A8_xpos + FP_FromInteger(slot > travellerSlot ? kBesideOffsetX : -kBesideOffsetX);
        pHero->field_AC_ypos = pAnchor->field_AC_ypos - FP_FromInteger(5);
        pHero->field_E8_LastLineYPos = pHero->field_AC_ypos;
        pHero->field_B4_velx = FP_FromInteger(0);
        pHero->field_B8_vely = FP_FromInteger(0);
        pHero->field_B0_path_number = gMap_507BA8.field_2_current_path;
        pHero->field_B2_lvl_number = gMap_507BA8.field_0_current_level;
        pHero->field_BC_sprite_scale = pAnchor->field_BC_sprite_scale;
        pHero->field_C6_scale = pAnchor->field_BC_sprite_scale == FP_FromInteger(1) ? 1 : 0;
        ResetTransit(*pHero); // nach der Groesse: Ebene passend zur neuen Groesse
        pHero->field_F4_pLine = nullptr; // faellt auf die Linie darunter, wie beim Spawn
        pHero->field_FC_current_motion = eAbeMotions::Motion_3_Fall_42E7F0;
        pHero->field_2A8_flags.Set(Flags_2A8::e2A8_Bit8_bLandSoft);
        CoopSetBorderIntent(slot, 0);
        sTravel.mParkedMask &= ~(1u << slot);
        sTravel.mInPlaceMask &= ~(1u << slot);
        LOG_INFO("COOPPROMPT Mitgenommen slot " << slot << " zu slot " << travellerSlot << " x " << FP_GetExponent(pHero->field_A8_xpos) << " y " << FP_GetExponent(pHero->field_AC_ypos)
                 << " pfad " << gMap_507BA8.field_2_current_path << " frame " << gnFrameCount_507670);
    }
}

u32 OthersMask(u32 slot)
{
    return ((1u << kMaxCoopPlayers) - 1u) & ~(1u << slot);
}

// Tuer, Brunnen, Portal: bis der Reisende abgesetzt ist, warten die anderen unsichtbar und ohne Linie (die Linie des
// alten Pfades gibt es nicht mehr) an ihrem Ort. Sie behalten Level und Pfad ihrer Koordinaten (oldLevel/oldPath), damit
// sie im neuen Pfad weder eine Scheinzelle bauen noch gesehen oder angegriffen werden (Abschluss-Review E-I1);
// PlacePartnersBeside setzt sie spaeter in den neuen Pfad.
void ParkPartners(u32 travellerSlot, s16 oldLevel, s16 oldPath)
{
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        Abe* pHero = Coop().mPlayers.HeroAt(slot);
        if (slot == travellerSlot || !SelfControlled(slot))
        {
            continue;
        }
        pHero->field_B2_lvl_number = static_cast<LevelIds>(oldLevel);
        pHero->field_B0_path_number = oldPath;
        CoopDropHeldThrowable(*pHero);
        if (pHero->field_1A0_portal)
        {
            pHero->field_1A0_portal = nullptr;
            pHero->field_19E_portal_sub_state = PortalSubStates::eJumpingInsidePortal_0;
        }
        if (pHero->field_FC_current_motion == eAbeMotions::Motion_156_DoorEnter_42D370)
        {
            pHero->field_110_state.door = AbeDoorStates::eAbeComesIn_0;
        }
        pHero->field_B4_velx = FP_FromInteger(0);
        pHero->field_B8_vely = FP_FromInteger(0);
        pHero->field_F4_pLine = nullptr;
        pHero->field_FC_current_motion = eAbeMotions::Motion_15_Null_42A210; // zeichnet nicht, tut nichts
        sTravel.mParkedMask |= (1u << slot);
        LOG_INFO("COOPPROMPT Wartet slot " << slot << " auf slot " << travellerSlot << " frame " << gnFrameCount_507670);
    }
}

// Geparkte Mitreisende ohne Reisenden freigeben (Reise verwaist, Sitzung zu Ende): sichtbar machen und fallen lassen.
// toActivePath: in den aktiven Pfad setzen (Geparkte behalten seit Abschluss-Review E-I1 den Pfad ihrer Koordinaten und
// stuenden sonst unsichtbar und eingefroren neben dem aktiven Pfad); nicht waehrend einer Handstein-Vorschau, dort
// parkt CoopTravelOnScreenChange sie gleich wieder an ihrem Ort.
void UnparkAll(const char* why, bool toActivePath = true)
{
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        Abe* pHero = Coop().mPlayers.HeroAt(slot);
        // Nur Lebende: wer beim Warten starb, behaelt seine Todes- bzw. Respawn-Bewegung (task-11-rereview N5).
        if (pHero && (sTravel.mParkedMask & (1u << slot)) && (CoopActiveSlotMask() & (1u << slot)))
        {
            ReleaseFromExit(*pHero);
            if (toActivePath)
            {
                pHero->field_B0_path_number = gMap_507BA8.field_2_current_path;
                pHero->field_B2_lvl_number = gMap_507BA8.field_0_current_level;
            }
            LOG_INFO("COOPPROMPT Freigegeben slot " << slot << " grund " << why << " frame " << gnFrameCount_507670);
        }
    }
    sTravel.mParkedMask = 0;
    sTravel.mInPlaceMask = 0;
}

// Abschluss-Review B-I1: waehrend einer Handstein-Vorschau in einem anderen Pfad an seinem Ort warten (unsichtbar, ohne
// Bewegung; Level und Pfad bleiben die seiner Koordinaten, CoopHeroFollowsScreenChange zieht ihn nicht mit).
void ParkInPlace(u32 slot, bool inPlace)
{
    Abe* pHero = Coop().mPlayers.HeroAt(slot);
    pHero->field_B4_velx = FP_FromInteger(0);
    pHero->field_B8_vely = FP_FromInteger(0);
    pHero->field_F4_pLine = nullptr;
    pHero->field_FC_current_motion = eAbeMotions::Motion_15_Null_42A210; // zeichnet nicht, tut nichts
    sTravel.mParkedMask |= (1u << slot);
    if (inPlace)
    {
        sTravel.mInPlaceMask |= (1u << slot);
    }
}

// Abschluss-Review B-I1: nach der Vorschau dort weiter, wo er stand (fallen bis auf die Linie darunter; die Linien sind
// nach dem Pfadwechsel neu, GoTo_Camera_445050 hat field_F4_pLine geloescht).
void ReleaseInPlace(u32 mask)
{
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        Abe* pHero = Coop().mPlayers.HeroAt(slot);
        if (!pHero || !(mask & (1u << slot)) || !(sTravel.mParkedMask & (1u << slot)) || !(CoopActiveSlotMask() & (1u << slot)))
        {
            continue;
        }
        ReleaseFromExit(*pHero);
        pHero->field_B0_path_number = gMap_507BA8.field_2_current_path;
        pHero->field_B2_lvl_number = gMap_507BA8.field_0_current_level;
        pHero->field_E8_LastLineYPos = pHero->field_AC_ypos;
        sTravel.mParkedMask &= ~(1u << slot);
        sTravel.mInPlaceMask &= ~(1u << slot);
        LOG_INFO("COOPPROMPT AmOrtFreigegeben slot " << slot << " x " << FP_GetExponent(pHero->field_A8_xpos) << " y " << FP_GetExponent(pHero->field_AC_ypos)
                 << " frame " << gnFrameCount_507670);
    }
}

void ClearPrompts()
{
    for (u32 slot = 0; slot < kTravelSlots; slot++)
    {
        sTravel.mSlots[slot] = TravelSlotState{};
        sTravel.mHeldValid[slot] = false;
        sTravel.mGrant[slot] = false;
        sTravel.mBackOut[slot] = false;
    }
}

// Steht das Portal des gemeldeten Ausgangs noch offen, und steht der Koerper noch davor?
bool PortalStillThere(const BaseAliveGameObject& body, const TravelExit& exit)
{
    const FP keep = ScaleToGridSize_41FA30(body.field_BC_sprite_scale) * FP_FromInteger(kPortalKeepGrid);
    if (FP_Abs(body.field_A8_xpos - FP_FromInteger(exit.mSrcX)) > keep || FP_Abs(body.field_AC_ypos - FP_FromInteger(exit.mSrcY)) > FP_FromInteger(40))
    {
        return false;
    }
    for (s32 i = 0; i < gBaseGameObject_list_9F2DF0->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObject_list_9F2DF0->ItemAt(i);
        if (!pObj)
        {
            break;
        }
        if (pObj->field_4_typeId != Types::eBirdPortal_65 || pObj->field_6_flags.Get(BaseGameObject::eDead_Bit3))
        {
            continue;
        }
        const auto pPortal = static_cast<const BirdPortal*>(pObj);
        if (FP_GetExponent(pPortal->field_18_xpos) == exit.mSrcX && FP_GetExponent(pPortal->field_28_ypos) == exit.mSrcY
            && pPortal->field_14_state == BirdPortal::PortalStates::ActivePortal_6)
        {
            return true;
        }
    }
    return false;
}

// Gemeldeter Ausgang des Slots fuer diesen Schritt: frisch gemeldet (letzter Frame), oder Rand bzw. Portal, solange er
// noch dort steht. Ein PathTransition-Feld allein oeffnet nie eine Frage (task-11-review I3).
TravelExit HeldExit(u32 slot)
{
    if (!sTravel.mHeldValid[slot])
    {
        return TravelExit{};
    }
    const TravelExit& held = sTravel.mHeld[slot];
    if (sTravel.mHeldFrame[slot] + 1 == gnFrameCount_507670)
    {
        return held;
    }
    const BaseAliveGameObject* pBody = SlotBody(slot);
    if (!pBody)
    {
        return TravelExit{};
    }
    if (held.mKind == TravelExitKind::eEdge)
    {
        TravelExit here;
        if (CoopPathExitAt(*pBody, here) && SameTravelExit(here, held))
        {
            return held;
        }
    }
    else if (held.mKind == TravelExitKind::ePortal)
    {
        if (CoopOnActivePath(*pBody) && PortalStillThere(*pBody, held))
        {
            return held;
        }
    }
    return TravelExit{};
}

// Zustimmung am Rand: der Anfragende reist noch in diesem Frame, auch wenn er gerade nicht laeuft ("beide wechseln
// sofort"). Ausgeloest erst direkt vor Map::ScreenChange_4444D0 (CoopTravelBeforeScreenChange), nach allen Updates, und
// nur wenn er dann noch auf demselben Feld steht (task-11-rereview N3).
void TravelAtEdgeNow(u32 slot)
{
    BaseAliveGameObject* pBody = SlotBody(slot);
    if (!pBody || !sTravel.mGrant[slot] || gMap_507BA8.field_6_state != Map::CamChangeStates::eInactive_0)
    {
        return; // dann reist er beim naechsten Schritt ueber den Rand (MapFollowMe_401D30)
    }
    TravelExit here;
    if (!CoopPathExitAt(*pBody, here) || !SameTravelExit(here, sTravel.mGrantExit[slot]))
    {
        return; // hat das Feld verlassen: die Zustimmung verfaellt im naechsten Schritt
    }
    const s32 localX = abs(FP_GetExponent(pBody->field_A8_xpos)) % 1024;
    const Map::MapDirections dir = localX < 512 ? Map::MapDirections::eMapLeft_0 : Map::MapDirections::eMapRight_1;
    if (gMap_507BA8.SetActiveCameraDelayed_444CA0(dir, pBody, -1))
    {
        LOG_INFO("COOPPROMPT RandSofort slot " << slot << " richtung " << static_cast<s32>(dir) << " frame " << gnFrameCount_507670);
    }
}

} // namespace

void CoopResetTravel()
{
    sTravel = TravelState{};
}

bool CoopPathExitAt(const BaseAliveGameObject& body, TravelExit& exit)
{
    if (!gMap_507BA8.field_D4_pPathData || !CoopOnActivePath(body))
    {
        return false;
    }
    const s16 x = FP_GetExponent(body.field_A8_xpos);
    const s16 y = FP_GetExponent(body.field_AC_ypos);
    if (x < 0 || y < 0)
    {
        return false;
    }
    auto pTlv = static_cast<Path_Change*>(gMap_507BA8.TLV_Get_At_446260(x, y, x, y, TlvTypes::PathTransition_1));
    if (!pTlv)
    {
        return false;
    }
    TravelExit e;
    e.mKind = TravelExitKind::eEdge;
    e.mLevel = static_cast<s16>(pTlv->field_18_level);
    e.mPath = pTlv->field_1A_path;
    e.mCamera = pTlv->field_1C_camera;
    e.mSrcX = pTlv->field_10_top_left.field_0_x;
    e.mSrcY = pTlv->field_10_top_left.field_2_y;
    if (DestOnActivePath(e))
    {
        return false;
    }
    exit = e;
    return true;
}

CoopGate CoopTravelGate(const BaseAliveGameObject& body, const TravelExit& exit)
{
    if (!CoopFreeRoam() || DestOnActivePath(exit))
    {
        return CoopGate::eGo;
    }
    const s32 slot = SlotOfBody(&body);
    if (slot < 0 || static_cast<u32>(slot) >= kTravelSlots)
    {
        return CoopGate::eGo;
    }
    sTravel.mHeld[slot] = exit;
    sTravel.mHeldFrame[slot] = gnFrameCount_507670;
    sTravel.mHeldValid[slot] = true;

    if (sTravel.mBackOut[slot])
    {
        sTravel.mBackOut[slot] = false;
        sTravel.mHeldValid[slot] = false;
        LOG_INFO("COOPPROMPT ZurueckAusDemAusgang slot " << slot << " art " << KindName(exit.mKind) << " frame " << gnFrameCount_507670);
        return CoopGate::eBack;
    }
    if (sTravel.mGrant[slot] && SameTravelExit(sTravel.mGrantExit[slot], exit))
    {
        sTravel.mGrant[slot] = false;
        sTravel.mHeldValid[slot] = false;
        sTravel.mSlots[slot] = TravelSlotState{};
        sTravel.mPendingSlot = slot;
        sTravel.mPendingKind = exit.mKind;
        sTravel.mPendingExit = exit;
        sTravel.mPendingFrame = gnFrameCount_507670;
        LOG_INFO("COOPPROMPT Reise slot " << slot << " art " << KindName(exit.mKind) << " level " << exit.mLevel << " pfad " << exit.mPath
                 << " kamera " << exit.mCamera << " frame " << gnFrameCount_507670);
        return CoopGate::eGo;
    }
    return CoopGate::eWait;
}

namespace {

bool HeroIsUp(u32 slot)
{
    const Abe* pHero = Coop().mPlayers.HeroAt(slot);
    return pHero && pHero->field_100_health > FP_FromInteger(0)
        && pHero->field_FC_current_motion != eAbeMotions::Motion_59_DeathDropFall_42CBE0
        && pHero->field_FC_current_motion != eAbeMotions::Motion_60_Dead_42C4C0
        && pHero->field_FC_current_motion != eAbeMotions::Motion_61_Respawn_42CD20;
}

bool HeroIsDead(u32 slot)
{
    const Abe* pHero = Coop().mPlayers.HeroAt(slot);
    return pHero
        && (pHero->field_FC_current_motion == eAbeMotions::Motion_59_DeathDropFall_42CBE0
            || pHero->field_FC_current_motion == eAbeMotions::Motion_60_Dead_42C4C0
            || pHero->field_FC_current_motion == eAbeMotions::Motion_61_Respawn_42CD20);
}

// Was der Abe aus der alten Welt festhaelt, wie beim Zerstoeren freigeben. Kill_Objects_451720 laesst Objekte mit
// Referenz stehen; sonst blieben Seil, Gesang, Aufzug oder Blende am neu geladenen Abe haengen.
void ReleaseHeroRefs(Abe& hero)
{
    const auto release = [](auto*& pObj)
    {
        if (pObj)
        {
            pObj->field_C_refCount--;
            pObj->field_6_flags.Set(BaseGameObject::eDead_Bit3);
            pObj = nullptr;
        }
    };
    if (hero.field_F8_pLiftPoint)
    {
        hero.field_F8_pLiftPoint->VRemove_451680(&hero);
        hero.field_F8_pLiftPoint->field_C_refCount--;
        hero.field_F8_pLiftPoint = nullptr;
    }
    if (hero.field_18C_pObjToPossess)
    {
        hero.field_18C_pObjToPossess->field_C_refCount--; // das Ziel selbst raeumt Kill_Objects weg
        hero.field_18C_pObjToPossess = nullptr;
    }
    release(hero.field_188_pOrbWhirlWind);
    release(hero.field_160_pRope);
    release(hero.field_158_pDeathFadeout);
    release(hero.field_164_pCircularFade);
    hero.field_15C_pThrowable = nullptr;
    hero.field_198_pThrowable = nullptr;
}

// Wie ein geladener Spielstand (SaveGame::Apply): Objekte weg, Welt und Slot 0 aus dem Speicherpunkt. Nur ausserhalb
// der Objekt-Updates aufrufen (Kill_Objects_451720 aendert die Liste).
void ReloadCheckpoint()
{
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        Abe* pHero = Coop().mPlayers.HeroAt(slot);
        if (pHero)
        {
            CoopDropHeldThrowable(*pHero);
            CoopOnHeroGone(slot); // Sperren frei, jeder steuert wieder seinen Abe
            pHero->field_19C_throwable_count = 0;
            ReleaseHeroRefs(*pHero);
        }
    }
    const WorldResetState reset = sTravel.mReset;
    CoopResetState(); // Schnappschuesse, Mudokon-Besitzer, Reisen: alles aus der alten Welt
    sTravel.mReset = reset;
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        if (Coop().mPlayers.HeroAt(slot))
        {
            CoopControlled(slot) = Coop().mPlayers.HeroAt(slot); // CoopResetState hat auch das geleert
        }
    }

    SaveGame::LoadFromMemory_459970(&gSaveBuffer_505668, 1);
    gSaveBuffer_505668.field_238_current_camera = gSaveBuffer_505668.field_216_saved_camera;
    gSaveBuffer_505668.field_234_current_level = gSaveBuffer_505668.field_212_saved_level;
    gSaveBuffer_505668.field_236_current_path = gSaveBuffer_505668.field_214_saved_path;
    sTravel.mReset.mSeenKilled = sKilledMudokons_5076BC;

    ParkInPlace(1, false);
    sTravel.mReloading = true;
}

// Slot 0 steht: Slot 1 daneben, beide bekommen dort ihren Speicherpunkt.
void FinishReload()
{
    const Abe* pFirst = Coop().mPlayers.HeroAt(0);
    if (!pFirst || pFirst->field_FC_current_motion == eAbeMotions::Motion_62_LoadedSaveSpawn_45ADD0
        || gMap_507BA8.field_6_state != Map::CamChangeStates::eInactive_0)
    {
        return;
    }
    sTravel.mReloading = false;
    Abe* pSecond = Coop().mPlayers.HeroAt(1);
    pSecond->field_100_health = FP_FromInteger(1);
    // Er kann aus dem Tod kommen: Spuren davon loeschen, wie es Apply bei Slot 0 tut.
    pSecond->field_106_shot = 0;
    pSecond->field_10A_flags.Clear(Flags_10A::e10A_Bit5_Electrocuted);
    pSecond->field_2A8_flags.Clear(Flags_2A8::e2A8_Bit6_bShrivel);
    PlacePartnersBeside(0, OthersMask(0));
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        Abe* pHero = Coop().mPlayers.HeroAt(slot);
        if (pHero && pHero->field_D0_pShadow)
        {
            pHero->field_D0_pShadow->field_14_flags.Set(Shadow::eBit2_Enabled);
        }
    }
    Coop().mArrivalPending = true;
    Coop().mArrivalSlot = 0;
}

// true: die Antworten dieses Takts gehoeren der Mudokon-Abfrage.
bool StepWorldResetPrompt()
{
    if (sTravel.mReloading)
    {
        FinishReload();
        return true;
    }

    const bool bothDead = HeroIsDead(0) && HeroIsDead(1);
    if (StepBothDead(sTravel.mBothDead, bothDead, gSaveBuffer_505668.field_236_current_path != 0,
                     gMap_507BA8.field_6_state == Map::CamChangeStates::eInactive_0, gnFrameCount_507670))
    {
        LOG_INFO("COOPRESET beide tot, Neustart frame " << gnFrameCount_507670);
        MusicController::PlayMusic_443810(MusicController::MusicTypes::eType0, Coop().mPlayers.HeroAt(0), 1, 0);
        ReloadCheckpoint();
        return true;
    }

    WorldResetIn in;
    in.mKilled = sKilledMudokons_5076BC;
    // Ohne Speicherpunkt (Pfad 0) gibt es nichts zu laden.
    in.mCheckpointKilled = gSaveBuffer_505668.field_236_current_path ? gSaveBuffer_505668.field_2A2_killed_mudokons : sKilledMudokons_5076BC;
    in.mBlocked = !Coop().mPlayers.HeroAt(1) || !HeroIsUp(0) || !HeroIsUp(1) || sTravel.mPendingSlot >= 0 || sTravel.mHomeValid
                  || TravelPromptAsks(sTravel.mSlots, 0) || TravelPromptAsks(sTravel.mSlots, 1)
                  || gMap_507BA8.field_6_state != Map::CamChangeStates::eInactive_0;
    for (u32 slot = 0; slot < kTravelSlots; slot++)
    {
        in.mYes[slot] = sTravel.mLatchYes[slot];
        in.mNo[slot] = sTravel.mLatchNo[slot];
    }

    const bool wasOpen = sTravel.mReset.mOpen;
    const WorldResetAction action = StepWorldReset(sTravel.mReset, in);
    if (action != WorldResetAction::eNone)
    {
        LOG_INFO("COOPRESET " << (action == WorldResetAction::eAsk ? "Frage" : action == WorldResetAction::eReset ? "Neustart" : "Abgelehnt")
                              << " tote " << in.mKilled << " frame " << gnFrameCount_507670);
    }
    if (action == WorldResetAction::eReset)
    {
        ReloadCheckpoint();
        return true;
    }
    return !in.mBlocked && (wasOpen || sTravel.mReset.mOpen);
}

} // namespace

void CoopStepTravelPrompts()
{
    if (!CoopFreeRoam())
    {
        if (sTravel.mStepped || sTravel.mPendingSlot >= 0 || sTravel.mParkedMask != 0)
        {
            UnparkAll("keinFreierModus"); // z. B. Sitzung zu Ende: niemand bleibt unsichtbar stehen
            sTravel = TravelState{};
        }
        return;
    }

    // COOPPROMPT: jeden Wechsel lebendig/nicht lebendig festhalten.
    static u32 sLoggedActive = 0xFFFFFFFF;
    const u32 active = CoopActiveSlotMask();
    if (active != sLoggedActive)
    {
        sLoggedActive = active;
        for (u32 slot = 0; slot < kTravelSlots; slot++)
        {
            if (const Abe* pHero = Coop().mPlayers.HeroAt(slot))
            {
                LOG_INFO("COOPPROMPT Zustand slot " << slot << " aktiv " << ((active >> slot) & 1u) << " leben " << FP_GetExponent(pHero->field_100_health * FP_FromInteger(100))
                         << " bewegung " << pHero->field_FC_current_motion << " x " << FP_GetExponent(pHero->field_A8_xpos) << " y " << FP_GetExponent(pHero->field_AC_ypos)
                         << " frame " << gnFrameCount_507670);
            }
        }
    }

    // Antworten jedes Takts merken, auch wenn kein Simulationsframe kommt (Lockstep-Pads, auf beiden PCs gleich).
    for (u32 slot = 0; slot < kTravelSlots; slot++)
    {
        bool yes = false;
        bool no = false;
        CoopNetplayAnswer(slot, yes, no);
        sTravel.mLatchYes[slot] = sTravel.mLatchYes[slot] || yes;
        sTravel.mLatchNo[slot] = sTravel.mLatchNo[slot] || no;
    }

    // Kein neuer Simulationsframe (Bildwechsel-Effekt haelt gnFrameCount_507670 an): nichts rechnen.
    if (sTravel.mStepped && sTravel.mLastStepFrame == gnFrameCount_507670)
    {
        return;
    }
    sTravel.mStepped = true;
    sTravel.mLastStepFrame = gnFrameCount_507670;

    if (CoopNetplayInSession() && StepWorldResetPrompt())
    {
        for (u32 slot = 0; slot < kTravelSlots; slot++)
        {
            sTravel.mLatchYes[slot] = false;
            sTravel.mLatchNo[slot] = false;
        }
        return;
    }

    // Verwaiste Reise aufloesen: der Reisende kam nie an (z. B. unterwegs gestorben).
    if (sTravel.mPendingSlot >= 0 && gnFrameCount_507670 - sTravel.mPendingFrame > kPendingTimeoutFrames)
    {
        LOG_INFO("COOPPROMPT ReiseVerwaist slot " << sTravel.mPendingSlot << " frame " << gnFrameCount_507670);
        UnparkAll("reiseVerwaist");
        sTravel.mPendingSlot = -1;
        sTravel.mPendingKind = TravelExitKind::eNone;
    }
    // Die Kamera kehrt nicht in den Pfad des Ankers zurueck: nicht ewig unsichtbar warten.
    // Abschluss-Review N2: Solange jemand den Handstein liest (Motion_88/89), wartet der Partner beliebig lange.
    bool handstoneReading = false;
    for (u32 s = 0; s < kTravelSlots; s++)
    {
        Abe* pReader = Coop().mPlayers.HeroAt(s);
        if (pReader && (pReader->field_FC_current_motion == eAbeMotions::Motion_88_HandstoneBegin_430590
                        || pReader->field_FC_current_motion == eAbeMotions::Motion_89_HandstoneEnd_430E80))
        {
            handstoneReading = true;
        }
    }
    if (handstoneReading && sTravel.mHomeValid)
    {
        sTravel.mHomeFrame = gnFrameCount_507670;
    }
    if (sTravel.mHomeValid && sTravel.mPendingSlot < 0 && gnFrameCount_507670 - sTravel.mHomeFrame > kPendingTimeoutFrames)
    {
        sTravel.mHomeValid = false;
        UnparkAll("keineRueckkehr");
    }

    TravelSlotIn in[kTravelSlots] = {};
    for (u32 slot = 0; slot < kTravelSlots; slot++)
    {
        Abe* pHero = Coop().mPlayers.HeroAt(slot);
        in[slot].mAlive = pHero && (CoopActiveSlotMask() & (1u << slot)) != 0;
        in[slot].mBusy = pHero && CoopControlled(slot) && CoopControlled(slot) != static_cast<BaseAliveGameObject*>(pHero);
        in[slot].mYes = sTravel.mLatchYes[slot];
        in[slot].mNo = sTravel.mLatchNo[slot];
        sTravel.mLatchYes[slot] = false;
        sTravel.mLatchNo[slot] = false;

        if (in[slot].mAlive)
        {
            in[slot].mExit = HeldExit(slot);
        }
        if (in[slot].mExit.mKind == TravelExitKind::eNone)
        {
            sTravel.mHeldValid[slot] = false;
            sTravel.mBackOut[slot] = false;
        }
        // Eine Zustimmung gilt nur, solange er am selben Ausgang steht, und nur kurz.
        if (sTravel.mGrant[slot] && (!SameTravelExit(sTravel.mGrantExit[slot], in[slot].mExit) || gnFrameCount_507670 - sTravel.mGrantFrame[slot] > kGrantFrames))
        {
            sTravel.mGrant[slot] = false;
            LOG_INFO("COOPPROMPT ZustimmungVerfallen slot " << slot << " frame " << gnFrameCount_507670);
        }
    }

    // Waehrend eine Zustimmung aussteht oder eine Reise laeuft, fragt niemand neu (hoechstens eine Reise zugleich).
    // Wer in Tuer oder Brunnen wartet, kommt mit seinem eigenen Nein trotzdem heraus (task-11-review I3).
    bool frozen = sTravel.mPendingSlot >= 0;
    for (u32 slot = 0; slot < kTravelSlots; slot++)
    {
        frozen = frozen || sTravel.mGrant[slot];
    }
    if (frozen)
    {
        for (u32 slot = 0; slot < kTravelSlots; slot++)
        {
            sTravel.mSlots[slot] = TravelSlotState{};
            if (in[slot].mNo && !sTravel.mGrant[slot] && TravelExitCanBackOut(in[slot].mExit.mKind))
            {
                sTravel.mBackOut[slot] = true;
            }
        }
        return;
    }

    TravelSlotOut out[kTravelSlots] = {};
    StepTravelPrompts(sTravel.mSlots, in, CoopNetplayInSession(), out);

    for (u32 slot = 0; slot < kTravelSlots; slot++)
    {
        const TravelExit& e = in[slot].mExit;
        if (out[slot].mAction == PromptAction::eAsk)
        {
            LOG_INFO("COOPPROMPT Frage slot " << slot << " fragt slot " << (1 - slot) << " art " << KindName(e.mKind) << " level " << e.mLevel << " pfad " << e.mPath
                     << " kamera " << e.mCamera << " frame " << gnFrameCount_507670);
        }
        else if (out[slot].mAction == PromptAction::eDeclined)
        {
            sTravel.mDeclined[slot] = true;
            sTravel.mDeclinedFrame[slot] = gnFrameCount_507670;
            LOG_INFO("COOPPROMPT Abgelehnt slot " << slot << " art " << KindName(e.mKind) << " frame " << gnFrameCount_507670);
        }
        if (out[slot].mBackOut)
        {
            sTravel.mBackOut[slot] = true;
        }
        if (out[slot].mGrant)
        {
            sTravel.mGrant[slot] = true;
            sTravel.mGrantExit[slot] = e;
            sTravel.mGrantFrame[slot] = gnFrameCount_507670;
            LOG_INFO("COOPPROMPT Zustimmung slot " << slot << " art " << KindName(e.mKind) << " anderer lebt " << static_cast<s32>(in[1 - slot].mAlive)
                     << " frame " << gnFrameCount_507670);
        }
    }
}

void CoopTravelBeforeScreenChange()
{
    if (!CoopFreeRoam() || sTravel.mPendingSlot >= 0)
    {
        return;
    }
    for (u32 slot = 0; slot < kTravelSlots; slot++)
    {
        if (sTravel.mGrant[slot] && sTravel.mGrantExit[slot].mKind == TravelExitKind::eEdge)
        {
            TravelAtEdgeNow(slot);
            return;
        }
    }
}

void CoopTravelOnScreenChange(bool pathChanged, bool sliceCam, s16 oldLevel, s16 oldPath)
{
    if (!CoopFreeRoam() || !pathChanged)
    {
        return;
    }
    ClearPrompts();
    const s16 newLevel = static_cast<s16>(gMap_507BA8.field_0_current_level);
    const s16 newPath = gMap_507BA8.field_2_current_path;
    const s32 slot = sTravel.mPendingSlot;
    const bool pendingInExit = slot >= 0 && sTravel.mPendingKind != TravelExitKind::eEdge;
    if (slot >= 0)
    {
        // Nur der Wechsel ins Ziel der Reise ist die Reise; am Rand muss ausserdem der Reisende ausgeloest haben. Jeder
        // andere Pfadwechsel (z. B. waehrend des Sprungs ins Portal) bricht die Reise ab (task-11-rereview N1).
        const TravelExit& dest = sTravel.mPendingExit;
        const bool isTrip = dest.mLevel == newLevel && dest.mPath == newPath
                         && (sTravel.mPendingKind == TravelExitKind::eEdge ? (sliceCam && SlotOfBody(gMap_507BA8.field_18_pAliveObj) == slot)
                                                                          : !sliceCam); // Tuer, Brunnen, Portal: nie ueber einen Rand (task-11-rereview2 R1)
        if (isTrip)
        {
            if (sTravel.mPendingKind == TravelExitKind::eEdge)
            {
                PlacePartnersBeside(static_cast<u32>(slot), OthersMask(static_cast<u32>(slot))); // der Ausloeser steht schon (VOnPathTransition)
                sTravel.mPendingSlot = -1;
                sTravel.mPendingKind = TravelExitKind::eNone;
            }
            else
            {
                ParkPartners(static_cast<u32>(slot), oldLevel, oldPath);
            }
            return;
        }
        LOG_INFO("COOPPROMPT ReiseAbgebrochen slot " << slot << " ziel " << dest.mLevel << "/" << dest.mPath << " wechsel " << newLevel << "/" << newPath
                 << " frame " << gnFrameCount_507670);
        UnparkAll("reiseAbgebrochen", !CoopHandstoneCamRequestThisFrame());
        sTravel.mPendingSlot = -1;
        sTravel.mPendingKind = TravelExitKind::eNone;
        // weiter wie ohne Reise: der Reisende steckt noch in Portal, Tuer oder Brunnen (oder hat dort schon die Kamera
        // gesetzt, Tuer-Zustand 5 bzw. Portal-Zustand 4/2) und wird unten auf jeden Fall herausgeholt
    }
    const u32 abortedTraveller = pendingInExit ? (1u << slot) : 0u;

    // Pfadwechsel ohne Abfrage (oben/unten, in der Luft ueber den Rand, Respawn, Handstein, besessener Gegner). Wer in
    // Tuer, Brunnen oder Portal wartet, verliert dabei TLV bzw. Portal: herausholen (task-11-review C1).
    u32 released = 0;
    for (u32 s = 0; s < kMaxCoopPlayers; s++)
    {
        Abe* pHero = Coop().mPlayers.HeroAt(s);
        if (pHero && SelfControlled(s) && (WaitingInExit(*pHero) || (abortedTraveller & (1u << s))))
        {
            ReleaseFromExit(*pHero);
            released |= (1u << s);
            LOG_INFO("COOPPROMPT AusAusgangGeholt slot " << s << " frame " << gnFrameCount_507670);
        }
    }

    // Ein Held (oder Elum mit Reiter) wechselt ueber einen Rand, ohne dass gefragt werden konnte: gemeinsame Reise,
    // niemand bleibt auf Koordinaten des alten Pfades stehen.
    const s32 trigger = sliceCam ? SlotOfBody(gMap_507BA8.field_18_pAliveObj) : -1;
    if (trigger >= 0)
    {
        LOG_INFO("COOPPROMPT ReiseOhneFrage slot " << trigger << " pfad " << newPath << " frame " << gnFrameCount_507670);
        PlacePartnersBeside(static_cast<u32>(trigger), OthersMask(static_cast<u32>(trigger)));
        sTravel.mHomeValid = false;
        return;
    }

    // Rueckkehr in den Pfad, aus dem eine Handstein-Vorschau kam (task-11-rereview N4, Abschluss-Review B-I1): wer aus
    // einem Ausgang geholt wurde, kommt neben den Anker (sein Ausgang ist weg); wer frei lief, macht dort weiter, wo er stand.
    if (sTravel.mHomeValid && newLevel == sTravel.mHomeLevel && newPath == sTravel.mHomePath)
    {
        const s32 anchor = sTravel.mHomeAnchor;
        sTravel.mHomeValid = false;
        LOG_INFO("COOPPROMPT Rueckkehr anker " << anchor << " amOrt " << sTravel.mInPlaceMask << " frame " << gnFrameCount_507670);
        ReleaseInPlace(sTravel.mInPlaceMask);
        if (anchor >= 0 && SelfControlled(static_cast<u32>(anchor)))
        {
            PlacePartnersBeside(static_cast<u32>(anchor), sTravel.mParkedMask);
        }
        UnparkAll("rueckkehr");
        return;
    }

    // Handstein-Vorschau in einem anderen Pfad (Abschluss-Review B-I1): niemand ist mitgezogen
    // (CoopHeroFollowsScreenChange). Jeder andere selbst gesteuerte Held wartet unsichtbar auf den Koordinaten seines
    // Pfades, bis die Kamera zurueckkehrt; sonst liefe er durch Linien und TLVs des Vorschau-Pfades. Wer reitet oder
    // etwas besitzt, bleibt mit seinem Koerper ebenfalls im alten Pfad stehen (Elum.cpp:3661).
    if (CoopHandstoneCamRequestThisFrame())
    {
        const s32 reader = sTravel.mHandstoneReader;
        u32 parkedNow = 0;
        for (u32 s = 0; s < kMaxCoopPlayers; s++)
        {
            if (static_cast<s32>(s) == reader || !SelfControlled(s) || (sTravel.mParkedMask & (1u << s)))
            {
                continue;
            }
            ParkInPlace(s, !(released & (1u << s)));
            parkedNow |= (1u << s);
        }
        if (!sTravel.mHomeValid)
        {
            sTravel.mHomeValid = true;
            sTravel.mHomeLevel = oldLevel;
            sTravel.mHomePath = oldPath;
            sTravel.mHomeAnchor = reader;
            sTravel.mHomeFrame = gnFrameCount_507670;
        }
        LOG_INFO("COOPPROMPT WartetAufRueckkehr maske " << parkedNow << " amOrt " << sTravel.mInPlaceMask << " anker " << reader << " pfad " << sTravel.mHomeLevel << "/"
                 << sTravel.mHomePath << " frame " << gnFrameCount_507670);
        return;
    }

    // Ohne Ausloeser (Respawn, fremdes SetActiveCam): Herausgeholte kommen neben einen, der nicht gewartet hat (z. B. den
    // Respawnenden, der schon am Speicherpunkt steht). Ohne Anker fallen sie sichtbar, wo sie sind.
    if (released != 0)
    {
        s32 anchor = -1;
        for (u32 s = 0; s < kMaxCoopPlayers && anchor < 0; s++)
        {
            if (!(released & (1u << s)) && SelfControlled(s))
            {
                anchor = static_cast<s32>(s);
            }
        }
        if (anchor >= 0)
        {
            LOG_INFO("COOPPROMPT NebenAnker maske " << released << " anker " << anchor << " frame " << gnFrameCount_507670);
            PlacePartnersBeside(static_cast<u32>(anchor), released);
        }
        else
        {
            LOG_INFO("COOPPROMPT OhneAnker maske " << released << " frame " << gnFrameCount_507670); // fallen sichtbar (ReleaseFromExit)
        }
    }
}

bool CoopTravelArrived(const Abe& hero)
{
    const s32 slot = Coop().mPlayers.SlotOf(const_cast<Abe*>(&hero));
    if (!CoopFreeRoam() || slot < 0 || slot != sTravel.mPendingSlot)
    {
        return false;
    }
    PlacePartnersBeside(static_cast<u32>(slot), OthersMask(static_cast<u32>(slot)));
    UnparkAll("reisenderAngekommen"); // wer nicht neben ihn passte (reitet, besitzt etwas), wird wenigstens sichtbar
    sTravel.mHomeValid = false;
    sTravel.mPendingSlot = -1;
    sTravel.mPendingKind = TravelExitKind::eNone;
    return true;
}

bool CoopTravelPending()
{
    return sTravel.mPendingSlot >= 0 || sTravel.mHomeValid; // auch: Herausgeholte warten auf die Rueckkehr
}

bool CoopTravelPromptAsks(u32 slot)
{
    return CoopFreeRoam() && slot < kTravelSlots
        && (TravelPromptAsks(sTravel.mSlots, slot) || (sTravel.mReset.mOpen && !sTravel.mReset.mYes[slot]));
}

bool CoopCamRequestPending()
{
    return CoopFreeRoam() && gMap_507BA8.field_6_state != Map::CamChangeStates::eInactive_0;
}

void CoopNoteHandstoneCamRequest(const Abe& reader)
{
    if (!CoopFreeRoam())
    {
        return;
    }
    sTravel.mHandstoneValid = true;
    sTravel.mHandstoneFrame = gnFrameCount_507670;
    sTravel.mHandstoneReader = Coop().mPlayers.SlotOf(const_cast<Abe*>(&reader));
}

bool CoopHandstoneCamRequestThisFrame()
{
    return CoopFreeRoam() && sTravel.mHandstoneValid && sTravel.mHandstoneFrame == gnFrameCount_507670 && sTravel.mHandstoneReader >= 0;
}

void CoopNoteDoorCamRequest(s16 doorId)
{
    if (!CoopFreeRoam())
    {
        return;
    }
    sTravel.mDoorReqValid = true;
    sTravel.mDoorReqFrame = gnFrameCount_507670;
    sTravel.mDoorReqId = doorId;
}

s16 CoopDoorCamRequestId()
{
    return (CoopFreeRoam() && sTravel.mDoorReqValid && sTravel.mDoorReqFrame == gnFrameCount_507670) ? sTravel.mDoorReqId : static_cast<s16>(-1);
}

bool CoopForcedTripBlocked(const BaseAliveGameObject& trigger, s16 level, s16 path)
{
    const s16 curLevel = static_cast<s16>(gMap_507BA8.field_0_current_level);
    const s16 curPath = gMap_507BA8.field_2_current_path;
    if (!CoopFreeRoam() || (level == curLevel && CoopNormalizePath(path) == curPath))
    {
        return false;
    }
    const s32 triggerSlot = SlotOfBody(&trigger);
    if (triggerSlot < 0)
    {
        return false; // besessener Gegner: wie bisher (CoopStrangerChangesPath)
    }
    // Wie Elum::vScreenChange_411340: diese Wechsel ueberlebt der Elum nicht.
    const bool elumDies = level != curLevel || static_cast<LevelIds>(curLevel) == LevelIds::eLines_2
                       || (static_cast<LevelIds>(curLevel) == LevelIds::eDesert_8 && CoopNormalizePath(path) == 9);
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        Abe* pHero = Coop().mPlayers.HeroAt(slot);
        if (static_cast<s32>(slot) == triggerSlot || !pHero || !(CoopActiveSlotMask() & (1u << slot)))
        {
            continue;
        }
        BaseAliveGameObject* pControlled = CoopControlled(slot);
        if (!pControlled || pControlled == static_cast<BaseAliveGameObject*>(pHero))
        {
            continue;
        }
        const bool ridesElum = gElum_507680 && pControlled == static_cast<BaseAliveGameObject*>(gElum_507680);
        if (!ridesElum || elumDies)
        {
            LOG_INFO("COOPPROMPT ReiseOhneFrageGesperrt slot " << triggerSlot << " anderer " << slot << (ridesElum ? " reitet" : " besitzt") << " ziel " << level << "/" << path
                     << " frame " << gnFrameCount_507670);
            return true;
        }
    }
    return false;
}

void CoopOnElumGone(const BaseAliveGameObject* pElum)
{
    if (!CoopFreeRoam() || !pElum)
    {
        return;
    }
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        if (Coop().mPlayers.HeroAt(slot) && CoopControlled(slot) == pElum)
        {
            LOG_INFO("COOPPROMPT ElumWeg slot " << slot << " frame " << gnFrameCount_507670);
            CoopOnHeroGone(slot); // Sperren frei, der Slot steuert wieder seinen Abe
        }
    }
}

// ---- Anzeige (lokal, nie Simulation) ----

namespace {

// Palette der Pausenmenue-Schrift (PauseMenu.cpp byte_4C5EE8).
const u8 kPromptFontPalette[32] = {0u, 0u, 33u, 132u, 66u, 136u, 99u, 140u, 132u, 144u, 165u, 20u, 231u, 28u, 8u, 33u,
                                   41u, 37u, 74u, 41u, 107u, 45u, 140u, 49u, 173u, 53u, 239u, 61u, 16u, 66u, 115u, 78u};
constexpr s32 kPromptMaxChars = 120;

// Eigene Schrift fuer den Text: Polygone im eigenen Speicher, nicht im Ressourcen-Heap der Simulation.
AliveFont sPromptFont = {};
Poly_FT4 sPromptPolys[2 * kPromptMaxChars] = {};
bool sPromptFontReady = false;

bool PromptFont()
{
    if (sPromptFontReady)
    {
        return true;
    }
    if (!sFontContext_4FFD68.field_8_atlas_array)
    {
        return false;
    }
    IRenderer::PalRecord rec;
    rec.depth = 16;
    if (!IRenderer::GetRenderer()->PalAlloc(rec))
    {
        LOG_ERROR("COOPPROMPT PalAlloc fehlgeschlagen");
        return false;
    }
    IRenderer::GetRenderer()->PalSetData(rec, kPromptFontPalette);
    std::memset(&sPromptFont, 0, sizeof(sPromptFont));
    sPromptFont.field_28_palette_rect.x = rec.x;
    sPromptFont.field_28_palette_rect.y = rec.y;
    sPromptFont.field_28_palette_rect.w = rec.depth;
    sPromptFont.field_28_palette_rect.h = 1;
    sPromptFont.field_30_poly_count = kPromptMaxChars;
    sPromptFont.field_20_fnt_poly_block_ptr = nullptr;
    sPromptFont.field_24_fnt_poly_array = sPromptPolys;
    sPromptFont.field_34_font_context = &sFontContext_4FFD68;
    sPromptFontReady = true;
    return true;
}

s32 DrawLine(PrimHeader** ppOt, const char* text, s16 y, u8 r, u8 g, u8 b, s32 polyOffset)
{
    const s32 width = static_cast<s32>(sPromptFont.MeasureWidth_41C2B0(text));
    const s16 x = static_cast<s16>(width >= 608 ? 16 : 184 - width / 2); // wie PauseMenu: Mitte 184
    return sPromptFont.DrawString_41C360(ppOt, text, x, y, TPageAbr::eBlend_0, 1, 0, Layer::eLayer_Menu_41, r, g, b, polyOffset, FP_FromInteger(1), 640, 0);
}

} // namespace

void CoopDrawTravelPrompt(PrimHeader** ppOt)
{
    if (!CoopFreeRoam())
    {
        return;
    }
    const u32 local = CoopNetplayLocalSlot();
    if (local >= kTravelSlots)
    {
        return;
    }
    const char* line1 = nullptr;
    const char* line2 = nullptr;
    if (TravelPromptAsks(sTravel.mSlots, local))
    {
        line1 = "Dein Freund will weiter. Mitkommen?";
        line2 = "J oder L3 = Ja     N oder R3 = Nein";
    }
    else if (sTravel.mReset.mOpen && sTravel.mReset.mYes[local])
    {
        line1 = "Warte auf deinen Freund ...";
    }
    else if (sTravel.mReset.mOpen)
    {
        line1 = "Mudokon gestorben. Neu versuchen?";
        line2 = "J oder L3 = Ja     N oder R3 = Nein";
    }
    else if (sTravel.mDeclined[local] && gnFrameCount_507670 - sTravel.mDeclinedFrame[local] < kDeclinedTextFrames)
    {
        line1 = "Dein Freund ist noch nicht so weit";
    }
    if (!line1 || !PromptFont())
    {
        return;
    }
    s32 polyOffset = DrawLine(ppOt, line1, 190, 127, 127, 127, 0);
    if (line2 && polyOffset < kPromptMaxChars - static_cast<s32>(std::strlen(line2)))
    {
        DrawLine(ppOt, line2, 210, 127, 127, 80, polyOffset);
    }
}

} // namespace AO
