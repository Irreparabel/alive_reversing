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
#include "Shadow.hpp"
#include "BirdPortal.hpp"
#include "CoopState.hpp"
#include "CoopNetplay.hpp"
#include "../AliveLibAE/Renderer/IRenderer.hpp"

namespace AO {

namespace {

// Simulationszustand (auf beiden PCs gleich, nur aus Spielzustand und Lockstep-Eingaben).
struct TravelState final
{
    TravelSlotState mSlots[kTravelSlots] = {};
    // Ausgang, an dem der Slot im letzten Frame gewartet hat (CoopTravelGate), mit gnFrameCount_507670 des Frames.
    TravelExit mHeld[kTravelSlots] = {};
    u32 mHeldFrame[kTravelSlots] = {};
    bool mHeldValid[kTravelSlots] = {};
    // Zustimmung: der Ausgang laesst den Slot beim naechsten Mal durch.
    bool mGrant[kTravelSlots] = {};
    TravelExit mGrantExit[kTravelSlots] = {};
    // Abgelehnt bzw. selbst abgebrochen: Tuer bzw. Brunnen lassen ihn heraus.
    bool mBackOut[kTravelSlots] = {};
    // Frame der letzten Ablehnung (Text beim Anfragenden).
    bool mDeclined[kTravelSlots] = {};
    u32 mDeclinedFrame[kTravelSlots] = {};
    // Laufende Reise: Slot des Reisenden, Art, Frame der Zustimmung; Maske der unsichtbar wartenden Mitreisenden.
    s32 mPendingSlot = -1;
    TravelExitKind mPendingKind = TravelExitKind::eNone;
    u32 mPendingFrame = 0;
    u32 mParkedMask = 0;
    // Letzter Frame, in dem CoopStepTravelPrompts gerechnet hat.
    bool mStepped = false;
    u32 mLastStepFrame = 0;
};

TravelState sTravel;

// Dauer des Textes "noch nicht so weit" in Frames.
constexpr u32 kDeclinedTextFrames = 120;
// Laenger dauert keine Reise; danach wird eine verwaiste Reise aufgeloest (der Reisende ist z. B. unterwegs gestorben).
constexpr u32 kPendingTimeoutFrames = 600;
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
const BaseAliveGameObject* SlotBody(u32 slot)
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
s32 SlotOfBody(const BaseAliveGameObject& body)
{
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        Abe* pHero = Coop().mPlayers.HeroAt(slot);
        if (!pHero)
        {
            continue;
        }
        if (static_cast<const BaseAliveGameObject*>(pHero) == &body)
        {
            return static_cast<s32>(slot);
        }
        if (gElum_507680 && &body == static_cast<const BaseAliveGameObject*>(gElum_507680) && CoopControlled(slot) == static_cast<BaseAliveGameObject*>(gElum_507680))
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

// Unsichtbar oder im Portal wartende Helden wieder normal machen (sichtbar, Schatten, Ebene).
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

// Alle anderen lebenden Abes (nicht reitend, nichts besitzend) neben den Koerper des Reisenden setzen.
void PlacePartnersBeside(u32 travellerSlot)
{
    const BaseAliveGameObject* pAnchor = SlotBody(travellerSlot);
    if (!pAnchor)
    {
        return;
    }
    const u32 activeMask = CoopActiveSlotMask();
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        Abe* pHero = Coop().mPlayers.HeroAt(slot);
        if (slot == travellerSlot || !pHero || !(activeMask & (1u << slot)) || CoopControlled(slot) != static_cast<BaseAliveGameObject*>(pHero))
        {
            continue;
        }
        CoopDropHeldThrowable(*pHero);
        ResetTransit(*pHero);
        pHero->field_A8_xpos = pAnchor->field_A8_xpos + FP_FromInteger(slot > travellerSlot ? kBesideOffsetX : -kBesideOffsetX);
        pHero->field_AC_ypos = pAnchor->field_AC_ypos - FP_FromInteger(5);
        pHero->field_E8_LastLineYPos = pHero->field_AC_ypos;
        pHero->field_B4_velx = FP_FromInteger(0);
        pHero->field_B8_vely = FP_FromInteger(0);
        pHero->field_B0_path_number = gMap_507BA8.field_2_current_path;
        pHero->field_B2_lvl_number = gMap_507BA8.field_0_current_level;
        pHero->field_BC_sprite_scale = pAnchor->field_BC_sprite_scale;
        pHero->field_C6_scale = pAnchor->field_BC_sprite_scale == FP_FromInteger(1) ? 1 : 0;
        pHero->field_10_anim.field_C_layer = pHero->field_BC_sprite_scale == FP_FromInteger(1) ? Layer::eLayer_AbeMenu_32 : Layer::eLayer_AbeMenu_Half_13;
        pHero->field_F4_pLine = nullptr; // faellt auf die Linie darunter, wie beim Spawn
        pHero->field_FC_current_motion = eAbeMotions::Motion_3_Fall_42E7F0;
        pHero->field_2A8_flags.Set(Flags_2A8::e2A8_Bit8_bLandSoft);
        CoopSetBorderIntent(slot, 0);
        LOG_INFO("COOPPROMPT Mitgenommen slot " << slot << " zu slot " << travellerSlot << " x " << FP_GetExponent(pHero->field_A8_xpos) << " y " << FP_GetExponent(pHero->field_AC_ypos)
                 << " pfad " << gMap_507BA8.field_2_current_path << " frame " << gnFrameCount_507670);
    }
    sTravel.mParkedMask = 0;
}

// Tuer, Brunnen, Portal: bis der Reisende abgesetzt ist, warten die anderen unsichtbar und ohne Linie (die Linie des
// alten Pfades gibt es nicht mehr) an ihrem Ort.
void ParkPartners(u32 travellerSlot)
{
    const u32 activeMask = CoopActiveSlotMask();
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        Abe* pHero = Coop().mPlayers.HeroAt(slot);
        if (slot == travellerSlot || !pHero || !(activeMask & (1u << slot)) || CoopControlled(slot) != static_cast<BaseAliveGameObject*>(pHero))
        {
            continue;
        }
        CoopDropHeldThrowable(*pHero);
        if (pHero->field_1A0_portal)
        {
            pHero->field_1A0_portal = nullptr;
            pHero->field_19E_portal_sub_state = PortalSubStates::eJumpingInsidePortal_0;
        }
        pHero->field_B4_velx = FP_FromInteger(0);
        pHero->field_B8_vely = FP_FromInteger(0);
        pHero->field_F4_pLine = nullptr;
        pHero->field_FC_current_motion = eAbeMotions::Motion_15_Null_42A210; // zeichnet nicht, tut nichts
        sTravel.mParkedMask |= (1u << slot);
        LOG_INFO("COOPPROMPT Wartet slot " << slot << " auf slot " << travellerSlot << " frame " << gnFrameCount_507670);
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

// Liest die Antwort-Bits eines Slots aus dem Lockstep-Frame (nur in einer Sitzung).
void Answer(u32 slot, bool& yes, bool& no)
{
    CoopNetplayAnswer(slot, yes, no);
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
    const s32 slot = SlotOfBody(body);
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
        sTravel.mPendingFrame = gnFrameCount_507670;
        LOG_INFO("COOPPROMPT Reise slot " << slot << " art " << KindName(exit.mKind) << " level " << exit.mLevel << " pfad " << exit.mPath
                 << " kamera " << exit.mCamera << " frame " << gnFrameCount_507670);
        return CoopGate::eGo;
    }
    return CoopGate::eWait;
}

void CoopStepTravelPrompts()
{
    if (!CoopFreeRoam())
    {
        if (sTravel.mStepped || sTravel.mPendingSlot >= 0)
        {
            sTravel = TravelState{};
        }
        return;
    }
    // Kein neuer Simulationsframe (Bildwechsel-Effekt haelt gnFrameCount_507670 an): nichts rechnen.
    if (sTravel.mStepped && sTravel.mLastStepFrame == gnFrameCount_507670)
    {
        return;
    }
    sTravel.mStepped = true;
    sTravel.mLastStepFrame = gnFrameCount_507670;

    // Verwaiste Reise aufloesen: der Reisende kam nie an (z. B. unterwegs gestorben).
    if (sTravel.mPendingSlot >= 0 && gnFrameCount_507670 - sTravel.mPendingFrame > kPendingTimeoutFrames)
    {
        LOG_INFO("COOPPROMPT ReiseVerwaist slot " << sTravel.mPendingSlot << " frame " << gnFrameCount_507670);
        const u32 parked = sTravel.mParkedMask;
        for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
        {
            Abe* pHero = Coop().mPlayers.HeroAt(slot);
            if (pHero && (parked & (1u << slot)))
            {
                ResetTransit(*pHero);
                pHero->field_FC_current_motion = eAbeMotions::Motion_3_Fall_42E7F0;
            }
        }
        sTravel.mParkedMask = 0;
        sTravel.mPendingSlot = -1;
        sTravel.mPendingKind = TravelExitKind::eNone;
    }

    const u32 activeMask = CoopActiveSlotMask();
    TravelSlotIn in[kTravelSlots] = {};
    for (u32 slot = 0; slot < kTravelSlots; slot++)
    {
        Abe* pHero = Coop().mPlayers.HeroAt(slot);
        in[slot].mAlive = pHero && (activeMask & (1u << slot)) != 0;
        in[slot].mBusy = pHero && CoopControlled(slot) && CoopControlled(slot) != static_cast<BaseAliveGameObject*>(pHero);
        Answer(slot, in[slot].mYes, in[slot].mNo);

        // Im letzten Frame an einem Ausgang gewartet (Tuer, Brunnen, Portal, Rand)? Sonst: steht er am Rand?
        if (in[slot].mAlive && sTravel.mHeldValid[slot] && sTravel.mHeldFrame[slot] + 1 == gnFrameCount_507670)
        {
            in[slot].mExit = sTravel.mHeld[slot];
        }
        else if (in[slot].mAlive)
        {
            const BaseAliveGameObject* pBody = SlotBody(slot);
            TravelExit edge;
            if (pBody && CoopPathExitAt(*pBody, edge))
            {
                in[slot].mExit = edge;
            }
        }
        if (in[slot].mExit.mKind == TravelExitKind::eNone)
        {
            sTravel.mHeldValid[slot] = false;
            sTravel.mBackOut[slot] = false;
        }
        // Eine Zustimmung gilt nur, solange er am selben Ausgang steht.
        if (sTravel.mGrant[slot] && !SameTravelExit(sTravel.mGrantExit[slot], in[slot].mExit))
        {
            sTravel.mGrant[slot] = false;
            LOG_INFO("COOPPROMPT ZustimmungVerfallen slot " << slot << " frame " << gnFrameCount_507670);
        }
    }

    // Waehrend eine Zustimmung aussteht oder eine Reise laeuft, fragt niemand neu (hoechstens eine Reise zugleich).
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
        if (out[slot].mGrant)
        {
            sTravel.mGrant[slot] = true;
            sTravel.mGrantExit[slot] = e;
            LOG_INFO("COOPPROMPT Zustimmung slot " << slot << " art " << KindName(e.mKind) << " anderer lebt " << static_cast<s32>(in[1 - slot].mAlive)
                     << " frame " << gnFrameCount_507670);
        }
        if (out[slot].mBackOut)
        {
            sTravel.mBackOut[slot] = true;
        }
    }
}

void CoopTravelOnScreenChange(bool pathChanged)
{
    if (!CoopFreeRoam() || !pathChanged)
    {
        return;
    }
    ClearPrompts();
    const s32 slot = sTravel.mPendingSlot;
    if (slot < 0)
    {
        return; // Neustart, besessener Gegner oder ohne Zustimmung: wie bisher
    }
    if (sTravel.mPendingKind == TravelExitKind::eEdge)
    {
        PlacePartnersBeside(static_cast<u32>(slot)); // der Ausloeser steht schon (VOnPathTransition)
        sTravel.mPendingSlot = -1;
        sTravel.mPendingKind = TravelExitKind::eNone;
    }
    else
    {
        ParkPartners(static_cast<u32>(slot));
    }
}

bool CoopTravelArrived(const Abe& hero)
{
    const s32 slot = Coop().mPlayers.SlotOf(const_cast<Abe*>(&hero));
    if (!CoopFreeRoam() || slot < 0 || slot != sTravel.mPendingSlot)
    {
        return false;
    }
    PlacePartnersBeside(static_cast<u32>(slot));
    sTravel.mPendingSlot = -1;
    sTravel.mPendingKind = TravelExitKind::eNone;
    return true;
}

bool CoopTravelPending()
{
    return sTravel.mPendingSlot >= 0;
}

bool CoopTravelPromptAsks(u32 slot)
{
    return CoopFreeRoam() && slot < kTravelSlots && TravelPromptAsks(sTravel.mSlots, slot);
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
