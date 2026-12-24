#include "stdafx_ao.h"
// COOP: Anzeige folgt dem lokalen Spieler, siehe CoopView.hpp.
#include "CoopView.hpp"

#include "../AliveLibCommon/Netplay/ObjectCell.hpp"
#include "../AliveLibCommon/Netplay/ViewSlot.hpp"
#include "../AliveLibAE/Math.hpp"

#include "logger.hpp"
#include "Map.hpp"
#include "ScreenManager.hpp"
#include "ScreenClipper.hpp"
#include "CameraSwapper.hpp"
#include "BaseGameObject.hpp"
#include "BaseAliveGameObject.hpp"
#include "Abe.hpp"
#include "Game.hpp"
#include "AmbientSound.hpp"
#include "DeathFadeOut.hpp" // Abschluss-Review D-1
#include "CoopState.hpp"
#include "CoopCells.hpp"
#include "CoopNetplay.hpp"

namespace AO {

// COOP: die fuenf Zufallsindizes wie in CoopNetplay.cpp (Zustandspruefsumme)
ALIVE_VAR_EXTERN(u8, sHintFlyRndSeed_4C6AA4);
ALIVE_VAR_EXTERN(u8, sLeafRandIdx_4D148C);
ALIVE_VAR_EXTERN(u8, sSlogRndSeed_9F11C4);
ALIVE_VAR_EXTERN(u8, sWellRndSeed_4D1488);

namespace {

// Alles hier ist lokale Anzeige und nie Teil der Simulation.
bool sHaveView = false;
CameraCell sView = {};
s32 sViewLevel = -1;
s32 sViewPath = -1;

bool sVramValid = false; // VRAM-Hintergrund zeigt sVramCell von sVramLevel/sVramPath
CameraCell sVramCell = {};
s32 sVramLevel = -1;
s32 sVramPath = -1;

bool sSimAmbience = false; // die Simulation hat den Umgebungston gesetzt (Map::Start_Sounds_For_Objects_In_Near_Cameras)

CameraSwapper* sSwapper = nullptr; // laufender Bildwechsel-Effekt des freien Modus
CameraCell sSwapperTarget = {};
bool sSwapperDecided = false; // im ersten Frame entschieden: blendet er auf diesem PC?
bool sSwapperShows = false;

bool InGameLevel()
{
    const LevelIds level = gMap_507BA8.field_0_current_level;
    return level != LevelIds::eMenu_0 && level != LevelIds::eCredits_10 && level != LevelIds::eNone && gMap_507BA8.field_D4_pPathData
        && pScreenManager_4FF7C8;
}

bool CameraReady(const Camera* pCam, CameraCell cell)
{
    return pCam && pCam->field_14_cam_x == cell.mX && pCam->field_16_cam_y == cell.mY && pCam->field_1A_level == gMap_507BA8.field_0_current_level
        && pCam->field_18_path == gMap_507BA8.field_2_current_path && (pCam->field_30_flags & 1) && pCam->field_C_ppBits && *pCam->field_C_ppBits;
}

// Zelle des Koerpers, den der Slot steuert (besessener Gegner, Elum, sonst der eigene Abe).
bool BodyCell(u32 slot, CameraCell& cell)
{
    Abe* pHero = Coop().mPlayers.HeroAt(slot);
    if (!pHero || pHero->field_6_flags.Get(BaseGameObject::eDead_Bit3))
    {
        return false;
    }
    BaseAliveGameObject* pBody = CoopControlled(slot);
    if (!pBody || pBody->field_6_flags.Get(BaseGameObject::eDead_Bit3))
    {
        pBody = pHero;
    }
    if (!CoopOnActivePath(*pBody))
    {
        return false;
    }
    cell = CoopCellOf(*pBody);
    return cell.mX != kNoCameraCell && cell.mY != kNoCameraCell;
}

// Abschluss-Review D-2: liest der Held des Slots gerade einen Handstein, dessen Vorschau die Simulationskamera zeigt?
bool ReadsHandstonePreview(u32 slot)
{
    const Abe* pHero = Coop().mPlayers.HeroAt(slot);
    if (!pHero || pHero->field_FC_current_motion != eAbeMotions::Motion_88_HandstoneBegin_430590 || pHero->field_170_hand_stone_type.mType != TlvTypes::HandStone_100)
    {
        return false;
    }
    const StoneStates state = pHero->field_110_state.stone;
    return state == StoneStates::eWaitForInput_6 || state == StoneStates::eSetActiveCamToAbeOrWaitForInput_7 || state == StoneStates::eSetActiveCamToAbe_12;
}

void ResetView()
{
    sHaveView = false;
    sVramValid = false;
    sSimAmbience = false;
}

// Umgebungston der vier Nachbarn der angezeigten Zelle, wie Map::Start_Sounds_For_Objects_In_Near_Cameras_4467D0,
// aber ohne MusicTrigger (gCoopAmbienceDisplayOnly).
void SetAmbience(CameraCell view)
{
    SND_Reset_Ambiance_4765E0();
    gCoopAmbienceDisplayOnly = true;
    const struct
    {
        CameraPos mDir;
        s32 mDx;
        s32 mDy;
    } around[4] = {{CameraPos::eCamLeft_3, -1, 0}, {CameraPos::eCamRight_4, 1, 0}, {CameraPos::eCamTop_1, 0, -1}, {CameraPos::eCamBottom_2, 0, 1}};
    for (const auto& a : around)
    {
        const CameraCell n{view.mX + a.mDx, view.mY + a.mDy};
        if (CoopCameraNumberAt(n) >= 0)
        {
            gMap_507BA8.Start_Sounds_For_Objects_In_Camera_4466A0(a.mDir, static_cast<s16>(n.mX), static_cast<s16>(n.mY));
        }
    }
    gCoopAmbienceDisplayOnly = false;
}

} // namespace

bool CoopViewOwnsBackground()
{
    return CoopFreeRoam() && InGameLevel();
}

Camera* CoopViewCameraOf(CameraCell cell)
{
    for (Camera* pCam : gMap_507BA8.field_34_camera_array)
    {
        if (CameraReady(pCam, cell))
        {
            return pCam;
        }
    }
    Camera* pRes = CoopCellResourceCamera(cell);
    return CameraReady(pRes, cell) ? pRes : nullptr;
}

void CoopUpdateView()
{
    if (!CoopFreeRoam() || !InGameLevel())
    {
        ResetView();
        return;
    }

    Map& map = gMap_507BA8;
    const s32 level = static_cast<s32>(map.field_0_current_level);
    const s32 path = map.field_2_current_path;
    const CameraCell sim = CoopCurrentCameraCell();
    const u32 slot = ViewSlot(true, CoopNetplayLocalSlot(), CoopCameraOwnerSlot());

    // Abschluss-Review D-2: waehrend der Handstein-Vorschau des lokalen Spielers zeigt er die Vorschau (die Kamera der
    // Map), nicht die Zelle seines Koerpers.
    const bool preview = ReadsHandstonePreview(slot);
    CameraCell wanted = {};
    const bool wantedReady = !preview && BodyCell(slot, wanted) && CoopViewCameraOf(wanted) != nullptr;
    const bool previousReady = !preview && sHaveView && sViewLevel == level && sViewPath == path && CoopViewCameraOf(sView) != nullptr;
    CameraCell view = ChooseViewCell(wantedReady, wanted, previousReady, sView, sim);
    Camera* pCam = CoopViewCameraOf(view);
    if (!pCam)
    {
        view = sim;
        pCam = map.field_34_camera_array[0];
    }

    const bool viewChanged = !sHaveView || sViewLevel != level || sViewPath != path || !SameCameraCell(sView, view);
    sHaveView = true;
    sView = view;
    sViewLevel = level;
    sViewPath = path;

    // Bildwechsel-Effekt: blendet nur auf dem PC, der seine Zielzelle erst jetzt zeigt. Sonst ist er hier unsichtbar,
    // sein Clip-Rechteck darf die Objekte nicht abschneiden.
    if (sSwapper && !sSwapperDecided)
    {
        sSwapperDecided = true;
        sSwapperShows = !sSwapper->field_6_flags.Get(BaseGameObject::eDead_Bit3) && SameCameraCell(view, sSwapperTarget) && !(sVramValid && sVramLevel == level && sVramPath == path && SameCameraCell(sVramCell, view));
    }
    if (sSwapper && !sSwapperShows && sSwapper->field_24_pSubObject)
    {
        sSwapper->field_24_pSubObject->Update_Clip_Rect_40BE40({0, 0}, {640, 240});
    }

    // Hintergrund
    if (pCam && pCam->field_C_ppBits && (!sVramValid || sVramLevel != level || sVramPath != path || !SameCameraCell(sVramCell, view)))
    {
        pScreenManager_4FF7C8->CoopUploadCameraToVRam(reinterpret_cast<u16**>(pCam->field_C_ppBits));
        if (!(sSwapper && sSwapperShows))
        {
            pScreenManager_4FF7C8->InvalidateRect_Layer3_406F20(0, 0, 640, 240); // sofort ganz, wie eInstantChange_0
        }
        sVramValid = true;
        sVramCell = view;
        sVramLevel = level;
        sVramPath = path;
    }

    // Ton
    if (viewChanged || (sSimAmbience && !SameCameraCell(view, sim)))
    {
        SetAmbience(view);
    }
    sSimAmbience = false;

    static CameraCell sLoggedSim = {};
    const bool simChanged = !SameCameraCell(sLoggedSim, sim);
    sLoggedSim = sim;
    if (viewChanged || simChanged)
    {
        LOG_INFO("COOPVIEW slot " << slot << " zelle " << view.mX << "/" << view.mY << " kamera " << sim.mX << "/" << sim.mY
                                  << (SameCameraCell(view, sim) ? " gleich" : " anders") << " frame " << gnFrameCount_507670);
    }
}

CoopViewRenderScope::CoopViewRenderScope()
{
    if (!CoopFreeRoam() || !InGameLevel())
    {
        return;
    }

    // Ganze Vordergrundkacheln gelten je Bild: nur die FG1s der angezeigten Zelle tragen sich beim Zeichnen ein.
    pScreenManager_4FF7C8->UnsetDirtyBits_FG1_406EF0();

    // Zufallsindizes sichern: was beim Zeichnen gezogen wird, faellt danach weg (auf beiden PCs gleich).
    mRng = true;
    mRngState[0] = AE_GetRndSeed();
    mRngState[1] = sHintFlyRndSeed_4C6AA4;
    mRngState[2] = sLeafRandIdx_4D148C;
    mRngState[3] = sSlogRndSeed_9F11C4;
    mRngState[4] = sWellRndSeed_4D1488;

    // Animationsskalierung: BaseAnimatedWithPhysicsGameObject::VRender_417DA0 setzt sie nur fuer Objekte im Bild, und
    // BaseAliveGameObject liest sie in der Simulation. Hier fuer alle lebenden Koerper des aktiven Pfades, damit das
    // Ergebnis nicht vom lokalen Bild abhaengt.
    Map& map = gMap_507BA8;
    for (s32 i = 0; i < gBaseAliveGameObjects_4FC8A0->Size(); i++)
    {
        BaseAliveGameObject* pObj = gBaseAliveGameObjects_4FC8A0->ItemAt(i);
        if (!pObj)
        {
            break;
        }
        // Abe::vRender_420F30 setzt sie selbst ohne Bildabfrage (ausser beim Schrumpfen), also nicht hier.
        if (pObj->field_4_typeId != Types::eAbe_43 && !pObj->field_6_flags.Get(BaseGameObject::eDead_Bit3) && pObj->field_10_anim.field_4_flags.Get(AnimFlags::eBit3_Render)
            && pObj->field_B2_lvl_number == map.field_0_current_level && pObj->field_B0_path_number == map.field_2_current_path)
        {
            pObj->field_10_anim.field_14_scale = pObj->field_BC_sprite_scale;
        }
    }

    if (!sHaveView || SameCameraCell(sView, CoopCurrentCameraCell()))
    {
        return;
    }
    const s32 camera = CoopCameraNumberAt(sView);
    if (camera < 0)
    {
        return;
    }
    mApplied = true;
    mCamX = map.field_20_camX_idx;
    mCamY = map.field_22_camY_idx;
    mCamera = map.field_4_current_camera;
    mOffsetX = map.field_2C_camera_offset.field_0_x;
    mOffsetY = map.field_2C_camera_offset.field_4_y;

    // Wie GoTo_Camera_445050 die Kamera einer Zelle setzt.
    map.field_20_camX_idx = static_cast<s16>(sView.mX);
    map.field_22_camY_idx = static_cast<s16>(sView.mY);
    map.field_4_current_camera = static_cast<s16>(camera);
    map.field_2C_camera_offset.field_0_x = FP_FromInteger(sView.mX * map.field_D4_pPathData->field_C_grid_width + 440);
    map.field_2C_camera_offset.field_4_y = FP_FromInteger(sView.mY * map.field_D4_pPathData->field_E_grid_height + 240);
}

CoopViewRenderScope::~CoopViewRenderScope()
{
    if (mApplied)
    {
        Map& map = gMap_507BA8;
        map.field_20_camX_idx = mCamX;
        map.field_22_camY_idx = mCamY;
        map.field_4_current_camera = mCamera;
        map.field_2C_camera_offset.field_0_x = mOffsetX;
        map.field_2C_camera_offset.field_4_y = mOffsetY;
    }
    if (mRng)
    {
        AE_SetRndSeed(mRngState[0]);
        sHintFlyRndSeed_4C6AA4 = mRngState[1];
        sLeafRandIdx_4D148C = mRngState[2];
        sSlogRndSeed_9F11C4 = mRngState[3];
        sWellRndSeed_4D1488 = mRngState[4];
    }
}

namespace
{
// Blende je Held-Slot (nur Anzeige). Bleibt gueltig, bis das Objekt zerstoert wird, auch nach dem Respawn.
const BaseGameObject* sHeroFade[kMaxCoopPlayers] = {};
} // namespace

void CoopViewTagHeroFade(const Abe& hero, const BaseGameObject* pFade)
{
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        if (Coop().mPlayers.HeroAt(slot) == &hero)
        {
            sHeroFade[slot] = pFade;
        }
    }
}

void CoopViewUntagFade(const BaseGameObject* pFade)
{
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        if (sHeroFade[slot] == pFade)
        {
            sHeroFade[slot] = nullptr;
        }
    }
}

bool CoopViewHidesPartnerFade(const BaseGameObject* pFade)
{
    if (!CoopFreeRoam() || !pFade)
    {
        return false;
    }
    const u32 local = CoopNetplayLocalSlot();
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        if (slot != local && sHeroFade[slot] == pFade)
        {
            return true;
        }
    }
    return false;
}

bool CoopViewHidesCell(CameraCell cell)
{
    return CoopFreeRoam() && cell.mX != kNoCameraCell && cell.mY != kNoCameraCell && !SameCameraCell(cell, CoopCurrentCameraCell());
}

void CoopViewStampAnchor(BaseGameObject& obj)
{
    if (CoopFreeRoam() && gMap_507BA8.field_D4_pPathData)
    {
        const CameraCell c = CoopCurrentCameraCell();
        obj.field_E_padding = PackHomeCell(c.mX, c.mY, gMap_507BA8.field_24_max_cams_x);
    }
}

bool CoopViewHidesAnchored(const BaseGameObject& obj)
{
    return CoopViewHidesCell(UnpackHomeCell(obj.field_E_padding, gMap_507BA8.field_24_max_cams_x));
}

void CoopViewAnchorShift(const BaseGameObject& obj, s32& dx, s32& dy)
{
    dx = 0;
    dy = 0;
    const Map& map = gMap_507BA8;
    if (!CoopFreeRoam() || !map.field_D4_pPathData)
    {
        return;
    }
    const CameraCell anchor = UnpackHomeCell(obj.field_E_padding, map.field_24_max_cams_x);
    if (anchor.mX == kNoCameraCell || anchor.mY == kNoCameraCell)
    {
        return;
    }
    const CameraCell now = CoopCurrentCameraCell();
    dx = (anchor.mX - now.mX) * map.field_D4_pPathData->field_C_grid_width;
    dy = (anchor.mY - now.mY) * map.field_D4_pPathData->field_E_grid_height;
}

void CoopViewNoteVramWritten()
{
    sVramValid = false;
}

void CoopViewNoteSimAmbience()
{
    sSimAmbience = true;
}

void CoopViewSwapperStarted(CameraSwapper* pSwapper, CameraCell target)
{
    sSwapper = pSwapper;
    sSwapperTarget = target;
    sSwapperDecided = false;
    sSwapperShows = false;
}

void CoopViewSwapperEnded(CameraSwapper* pSwapper)
{
    if (sSwapper == pSwapper)
    {
        sSwapper = nullptr;
        sSwapperDecided = false;
        sSwapperShows = false;
    }
}

} // namespace AO
