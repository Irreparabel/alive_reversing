#include "stdafx_ao.h"
// COOP: Zusatzzellen im freien Modus, siehe CoopCells.hpp.
#include "CoopCells.hpp"

#include <string>
#include <vector>

#include "../AliveLibCommon/Netplay/ObjectCell.hpp"
#include "../AliveLibCommon/Netplay/CellCamera.hpp"
#include "CoopCamera.hpp"

#include "logger.hpp"
#include "Map.hpp"
#include "ScreenManager.hpp"
#include "ResourceManager.hpp"
#include "BaseGameObject.hpp"
#include "BaseAliveGameObject.hpp"
#include "Abe.hpp"
#include "Game.hpp"
#include "Function.hpp"
#include "stdlib.hpp"
#include "CoopState.hpp"
#include "Events.hpp"

namespace AO {

namespace {

// COOP: Kamera, die nur Ressourcen einer Zelle haelt (Animationen der Objekte, .CAM), neben field_34_camera_array.
struct ResourceCamera final
{
    CameraCell mCell;
    Camera* mCamera;
};

ActiveCells sActive;                  // alle aktiven Zellen, die Kamerazelle eingeschlossen
ActiveCells sBuilt;                   // gebaute Zusatzzellen (ohne Kamerazelle), in Bau-Reihenfolge
std::vector<ResourceCamera> sResCams; // Ressourcen der Zusatzzellen und ihrer Nachbarn
s32 sBuiltLevel = -1;
s32 sBuiltPath = -1;

bool InPath(CameraCell cell)
{
    return cell.mX >= 0 && cell.mY >= 0 && cell.mX < gMap_507BA8.field_24_max_cams_x && cell.mY < gMap_507BA8.field_26_max_cams_y;
}

// Nur Zellen mit Kamera zaehlen: ausserhalb des Pfades oder in einer leeren Zelle gibt es nichts zu bauen.
void AddIfCamera(ActiveCells& cells, CameraCell cell)
{
    if (cell.mX != kNoCameraCell && cell.mY != kNoCameraCell && CoopCameraNumberAt(cell) >= 0)
    {
        cells.Add(cell);
    }
}

void FreeResourceCameras(std::vector<ResourceCamera>& cams)
{
    if (cams.empty())
    {
        return;
    }
    // Wie GoTo_Camera_445050: erst die Dateiteile loesen, Ladeschleife leeren, dann die Kameras selbst.
    for (ResourceCamera& rc : cams)
    {
        ResourceManager::Free_Resources_For_Camera_447170(rc.mCamera);
    }
    ResourceManager::LoadingLoop_41EAD0(FALSE);
    for (ResourceCamera& rc : cams)
    {
        rc.mCamera->dtor_444700();
        ao_delete_free_447540(rc.mCamera);
        rc.mCamera = nullptr;
    }
    cams.clear();
}

// Ressourcen-Kameras an sBuilt anpassen: je gebaute Zelle sie selbst und ihre vier Nachbarn. Neue zuerst laden,
// dann die nicht mehr gebrauchten freigeben, damit gemeinsame Ressourcen nicht kurz verschwinden.
void RefreshResourceCameras()
{
    std::vector<ResourceCamera> old;
    old.swap(sResCams);

    for (u32 i = 0; i < sBuilt.mCount; i++)
    {
        const CameraCell c = sBuilt.mCells[i];
        const CameraCell around[5] = {c, {c.mX + 1, c.mY}, {c.mX - 1, c.mY}, {c.mX, c.mY + 1}, {c.mX, c.mY - 1}};
        for (const CameraCell& n : around)
        {
            if (!InPath(n))
            {
                continue;
            }
            bool have = false;
            for (const ResourceCamera& rc : sResCams)
            {
                if (SameCameraCell(rc.mCell, n))
                {
                    have = true;
                    break;
                }
            }
            if (have)
            {
                continue;
            }
            Camera* pCam = nullptr;
            for (ResourceCamera& rc : old)
            {
                if (rc.mCamera && SameCameraCell(rc.mCell, n))
                {
                    pCam = rc.mCamera;
                    rc.mCamera = nullptr;
                    break;
                }
            }
            if (!pCam)
            {
                pCam = gMap_507BA8.Create_Camera_445BE0(static_cast<s16>(n.mX), static_cast<s16>(n.mY), 0);
                if (!pCam)
                {
                    continue; // leere Zelle
                }
                gMap_507BA8.Load_Path_Items_445DA0(pCam, LoadMode::ConstructObject_0);
            }
            sResCams.push_back({n, pCam});
        }
    }

    // Blockierend: vor dem Bauen muessen alle Ressourcen da sein (deterministisch auf beiden PCs).
    ResourceManager::LoadingLoop_41EAD0(FALSE);

    std::vector<ResourceCamera> unused;
    for (ResourceCamera& rc : old)
    {
        if (rc.mCamera)
        {
            unused.push_back(rc);
        }
    }
    FreeResourceCameras(unused);
}

bool InGameLevel()
{
    const LevelIds level = gMap_507BA8.field_0_current_level;
    return level != LevelIds::eMenu_0 && level != LevelIds::eCredits_10 && level != LevelIds::eNone && gMap_507BA8.field_D4_pPathData;
}

// pMoved steht nach dem laufenden Bildwechsel in movedTo (der Ausloeser eines Schritts, VSetXSpawn/VSetYSpawn in
// Map::Handle_PathTransition_444DD0); sonst nullptr.
ActiveCells CollectActiveCells(CameraCell camera, const BaseAliveGameObject* pMoved, CameraCell movedTo)
{
    const auto cellOf = [&](const BaseAliveGameObject& obj) {
        return (pMoved && &obj == pMoved) ? movedTo : CoopCellOf(obj);
    };
    ActiveCells cells; // nur die Slot-Zellen; die Kamerazelle setzt ActiveCellsWithCamera davor
    const u32 activeMask = CoopActiveSlotMask();
    // Slot-Reihenfolge auf beiden PCs gleich: nie der lokale Spieler zuerst.
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        Abe* pHero = Coop().mPlayers.HeroAt(slot);
        if (!pHero)
        {
            continue;
        }
        if (!(activeMask & (1u << slot)))
        {
            // COOP: Task 9, ein Held im Respawn steht nach Schritt 1 an seinem Speicherpunkt (eOwnCheckpoint): diese
            // Zelle wird schon jetzt aktiv, damit sie gebaut ist, wenn er erscheint.
            // Waehrend eine Ankunft offen ist, stehen seine Koordinaten evtl. noch im alten Pfad (CoopSetCheckpointsOnArrival
            // setzt ihn um).
            if (CoopRespawnPlaced(*pHero) && CoopOnActivePath(*pHero) && !Coop().mArrivalPending)
            {
                AddIfCamera(cells, cellOf(*pHero));
            }
            continue;
        }
        if (CoopOnActivePath(*pHero))
        {
            AddIfCamera(cells, cellOf(*pHero));
        }
        BaseAliveGameObject* pControlled = CoopControlled(slot);
        if (pControlled && pControlled != static_cast<BaseAliveGameObject*>(pHero) && CoopOnActivePath(*pControlled))
        {
            AddIfCamera(cells, cellOf(*pControlled));
        }
    }
    // COOP: Kamerazelle zuerst, damit ein Ueberlauf sie nie verdraengt.
    return ActiveCellsWithCamera(camera, cells.mCells, cells.mCount);
}

ActiveCells CollectActiveCells()
{
    return CollectActiveCells(CoopCurrentCameraCell(), nullptr, CameraCell{});
}

// Zelle der Kamera mit dieser Nummer im aktiven Pfad (wie GoTo_Camera_445050 sie ueber den Namen sucht).
bool CellOfCameraNumber(s32 camera, CameraCell& cell)
{
    for (s32 y = 0; y < gMap_507BA8.field_26_max_cams_y; y++)
    {
        for (s32 x = 0; x < gMap_507BA8.field_24_max_cams_x; x++)
        {
            if (CoopCameraNumberAt(CameraCell{x, y}) == camera)
            {
                cell = CameraCell{x, y};
                return true;
            }
        }
    }
    return false;
}

// Darf dieses Objekt die Zellwechsel-Aufraeumung bekommen? Helden nie (ihr VScreenChanged zieht sie auf den
// Zielpfad, CoopHeroFollowsScreenChange), lebende Objekte nur auf dem aktiven Pfad (ein gestrandeter Held oder
// Gegner auf einem anderen Pfad liegt nur zufaellig in derselben Zellnummer).
bool LeaveCleanupApplies(BaseGameObject& obj)
{
    if (obj.field_4_typeId == Types::eAbe_43 && Coop().mPlayers.SlotOf(static_cast<Abe*>(&obj)) >= 0)
    {
        return false;
    }
    if (obj.field_6_flags.Get(BaseGameObject::eIsBaseAliveGameObject_Bit6) && !CoopOnActivePath(static_cast<BaseAliveGameObject&>(obj)))
    {
        return false;
    }
    return true;
}

// COOP: Zellen, die ohne Bildwechsel aus der aktiven Menge fallen (B geht allein weiter): ihre Objekte bekommen
// VScreenChanged wie in Map::ScreenChange_4444D0 (dort zweimal je Objekt), tote ohne Referenz werden entfernt.
void ScreenChangeLeftCells(const ActiveCells& left)
{
    s32 called = 0;
    s32 removed = 0;
    for (s32 pass = 0; pass < 2; pass++)
    {
        for (s32 j = 0; j < gBaseGameObject_list_9F2DF0->Size(); j++)
        {
            BaseGameObject* pItem = gBaseGameObject_list_9F2DF0->ItemAt(j);
            if (!pItem)
            {
                break;
            }
            if (!left.Contains(CoopObjectCell(*pItem)) || !LeaveCleanupApplies(*pItem))
            {
                continue;
            }
            pItem->VScreenChanged();
            if (pass == 0)
            {
                called++;
            }
            if (pItem->field_6_flags.Get(BaseGameObject::eDead_Bit3) && pItem->field_C_refCount == 0)
            {
                j = gBaseGameObject_list_9F2DF0->RemoveAt(j);
                pItem->VDestructor(1);
                removed++;
            }
        }
    }

    // Nur Ausgabe: was in den verlassenen Zellen weiterlaeuft (wie im Original nach einem Bildwechsel).
    s32 survivors = 0;
    std::string types;
    for (s32 j = 0; j < gBaseGameObject_list_9F2DF0->Size(); j++)
    {
        BaseGameObject* pItem = gBaseGameObject_list_9F2DF0->ItemAt(j);
        if (!pItem)
        {
            break;
        }
        if (!pItem->field_6_flags.Get(BaseGameObject::eDead_Bit3) && left.Contains(CoopObjectCell(*pItem)) && LeaveCleanupApplies(*pItem))
        {
            survivors++;
            if (survivors <= 8)
            {
                types += " " + std::to_string(static_cast<s32>(pItem->field_4_typeId));
            }
        }
    }
    for (u32 i = 0; i < left.mCount; i++)
    {
        LOG_INFO("COOPCELL leave " << left.mCells[i].mX << " " << left.mCells[i].mY << " " << gnFrameCount_507670);
    }
    LOG_INFO("COOPDIAG CellLeave screenchanged " << called << " entfernt " << removed << " laufenWeiter " << survivors << " typen" << types);
}

bool sRebuildPending = false;   // Welt-Reset gesehen, Zusatzzellen nach seinem Ende neu bestuecken
ActiveCells sScreenChangeAfter; // Menge nach dem laufenden Bildwechsel (CoopScreenChangeBegin)
s32 sActiveLevel = -1;          // Level/Pfad, fuer die sActive gilt
s32 sActivePath = -1;
CameraCell sLastSlotCell[kMaxCoopPlayers] = {}; // nur fuer das Log
bool sLastSlotCellValid[kMaxCoopPlayers] = {};

void LogSlotCells()
{
    const CameraCell camera = CoopCurrentCameraCell();
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        Abe* pHero = Coop().mPlayers.HeroAt(slot);
        if (!pHero || !CoopOnActivePath(*pHero))
        {
            sLastSlotCellValid[slot] = false;
            continue;
        }
        const CameraCell cell = CoopCellOf(*pHero);
        if (!sLastSlotCellValid[slot] || !SameCameraCell(cell, sLastSlotCell[slot]))
        {
            LOG_INFO("COOPDIAG SlotCell slot " << slot << " zelle " << cell.mX << "/" << cell.mY << " kamera " << camera.mX << "/" << camera.mY
                     << " eigner " << CoopCameraOwnerSlot() << " frame " << gnFrameCount_507670);
            sLastSlotCell[slot] = cell;
            sLastSlotCellValid[slot] = true;
        }
    }
}

} // namespace

bool CoopScreenChangeBegin()
{
    sScreenChangeAfter = ActiveCells{};
    Map& map = gMap_507BA8;
    if (!CoopFreeRoam() || !InGameLevel() || map.field_E0_save_data)
    {
        return false; // Spielstand zurueckgeschrieben (Tod): alles neu wie im Original
    }

    LevelIds level = map.field_A_level;
    s32 path = map.field_C_path ? map.field_C_path : 1;
    s32 camera = map.field_E_camera;
    const BaseAliveGameObject* pMoved = nullptr;
    CameraCell target = CoopCurrentCameraCell();
    bool byNumber = true;

    if (map.field_6_state == Map::CamChangeStates::eSliceCam_1)
    {
        // Wie Handle_PathTransition_444DD0: PathTransition unter dem Ausloeser, sonst ein Schritt in field_14_direction.
        BaseAliveGameObject* pTrigger = map.field_18_pAliveObj;
        const Path_Change* pTlv = pTrigger
            ? static_cast<const Path_Change*>(map.TLV_Get_At_446260(FP_GetExponent(pTrigger->field_A8_xpos), FP_GetExponent(pTrigger->field_AC_ypos),
                                                                    FP_GetExponent(pTrigger->field_A8_xpos), FP_GetExponent(pTrigger->field_AC_ypos),
                                                                    TlvTypes::PathTransition_1))
            : nullptr;
        if (pTlv)
        {
            level = pTlv->field_18_level;
            path = pTlv->field_1A_path ? pTlv->field_1A_path : 1;
            camera = pTlv->field_1C_camera;
        }
        else
        {
            level = map.field_0_current_level;
            path = map.field_2_current_path;
            byNumber = false;
            switch (map.field_14_direction)
            {
                case Map::MapDirections::eMapLeft_0:
                    target.mX--;
                    break;
                case Map::MapDirections::eMapRight_1:
                    target.mX++;
                    break;
                case Map::MapDirections::eMapTop_2:
                    target.mY--;
                    break;
                case Map::MapDirections::eMapBottom_3:
                    target.mY++;
                    break;
            }
        }
        pMoved = pTrigger; // VSetXSpawn/VSetYSpawn bzw. VOnPathTransition setzen ihn in die Zielzelle
    }
    else if (map.field_6_state != Map::CamChangeStates::eInstantChange_2)
    {
        return false;
    }

    if (level != map.field_0_current_level || path != map.field_2_current_path)
    {
        return false;
    }
    if (byNumber && !CellOfCameraNumber(camera, target))
    {
        return false;
    }
    if (CoopCameraNumberAt(target) < 0)
    {
        return false;
    }
    sScreenChangeAfter = CollectActiveCells(target, pMoved, target);
    return true;
}

const ActiveCells& CoopScreenChangeAfter()
{
    return sScreenChangeAfter;
}

void CoopScreenChangeEnd(bool samePath, s32 kept)
{
    if (!CoopFreeRoam())
    {
        return;
    }
    Map& map = gMap_507BA8;
    if (samePath)
    {
        // Die Menge gilt ab jetzt; faellt eine ihrer Zellen spaeter heraus, raeumt CoopUpdateActiveCells sie ab.
        sActive = sScreenChangeAfter;
        sActiveLevel = static_cast<s32>(map.field_0_current_level);
        sActivePath = map.field_2_current_path;
        std::string cells;
        for (u32 i = 0; i < sActive.mCount; i++)
        {
            cells += " " + std::to_string(sActive.mCells[i].mX) + "/" + std::to_string(sActive.mCells[i].mY);
        }
        LOG_INFO("COOPDIAG ScreenChangeKeep behalten " << kept << " zellen" << cells << " frame " << gnFrameCount_507670);
        return;
    }

    sActive = ActiveCells{};
    sActiveLevel = -1;
    sActivePath = -1;
    if (map.field_A_level != map.field_0_current_level || (map.field_C_path ? map.field_C_path : 1) != map.field_2_current_path)
    {
        // Bauzellen tragen keinen Pfad: wer den Pfadwechsel ohne Position ueberlebt, zaehlt im neuen Pfad zu keiner
        // Zelle und bekommt VScreenChanged wie heute. GoTo_Camera_445050 baut und stempelt danach neu.
        for (s32 i = 0; i < gBaseGameObject_list_9F2DF0->Size(); i++)
        {
            BaseGameObject* pItem = gBaseGameObject_list_9F2DF0->ItemAt(i);
            if (!pItem)
            {
                break;
            }
            pItem->field_E_padding = kNoHomeCell;
        }
    }
}

const ActiveCells& CoopActiveCells()
{
    return sActive;
}

bool CoopCellActive(FP xpos, FP ypos)
{
    if (!gMap_507BA8.field_D4_pPathData)
    {
        return false;
    }
    return sActive.Contains(CameraCellOf(FP_GetExponent(xpos), FP_GetExponent(ypos), gMap_507BA8.field_D4_pPathData->field_C_grid_width, gMap_507BA8.field_D4_pPathData->field_E_grid_height));
}

// COOP: Task 8, siehe CoopCamera.hpp. Ohne freien Modus genau die Originalabfrage.
namespace {

bool CoopCameraQueryApplies(s32 level, s32 path)
{
    return static_cast<LevelIds>(level) == gMap_507BA8.field_0_current_level && path == gMap_507BA8.field_2_current_path
        && gMap_507BA8.field_D4_pPathData && !Event_Get_417250(kEventDeathReset_4);
}

bool RectInCellCamera(CameraCell cell, const PSX_RECT& rect, s16 width)
{
    const auto* pPath = gMap_507BA8.field_D4_pPathData;
    return RectRelativeToCellCamera(cell, pPath->field_C_grid_width, pPath->field_E_grid_height, rect.x, rect.y, rect.w, rect.h, width != 0) == CellCameraPos::eCurrent;
}

PSX_RECT PointRect(FP xpos, FP ypos)
{
    PSX_RECT rect = {};
    rect.x = FP_GetExponent(xpos);
    rect.w = FP_GetExponent(xpos);
    rect.y = FP_GetExponent(ypos);
    rect.h = FP_GetExponent(ypos);
    return rect;
}

bool RectInActiveCamera(const PSX_RECT& rect, s16 width)
{
    for (u32 i = 0; i < sActive.mCount; i++)
    {
        if (RectInCellCamera(sActive.mCells[i], rect, width))
        {
            return true;
        }
    }
    return false;
}

} // namespace

s16 CoopInActiveCamera(s32 level, s32 path, FP xpos, FP ypos, s16 width)
{
    if (!CoopFreeRoam() || sActive.mCount == 0)
    {
        return gMap_507BA8.Is_Point_In_Current_Camera_4449C0(level, path, xpos, ypos, width);
    }
    if (!CoopCameraQueryApplies(level, path))
    {
        return FALSE;
    }
    return RectInActiveCamera(PointRect(xpos, ypos), width) ? TRUE : FALSE;
}

s16 CoopInCameraOf(FP obsX, FP obsY, s32 level, s32 path, FP xpos, FP ypos, s16 width)
{
    if (!CoopFreeRoam() || sActive.mCount == 0)
    {
        return gMap_507BA8.Is_Point_In_Current_Camera_4449C0(level, path, xpos, ypos, width);
    }
    if (!CoopCameraQueryApplies(level, path))
    {
        return FALSE;
    }
    const auto* pPath = gMap_507BA8.field_D4_pPathData;
    const CameraCell obsCell = CameraCellOf(FP_GetExponent(obsX), FP_GetExponent(obsY), pPath->field_C_grid_width, pPath->field_E_grid_height);
    if (!sActive.Contains(obsCell))
    {
        return FALSE;
    }
    return RectInCellCamera(obsCell, PointRect(xpos, ypos), width) ? TRUE : FALSE;
}

bool CoopObjInActiveCamera(BaseAnimatedWithPhysicsGameObject& obj)
{
    if (!CoopFreeRoam() || sActive.mCount == 0)
    {
        return obj.Is_In_Current_Camera_417CC0() == CameraPos::eCamCurrent_0;
    }
    // Wie upstream ohne Vergleich von Level/Pfad des Objekts.
    if (!gMap_507BA8.field_D4_pPathData || Event_Get_417250(kEventDeathReset_4))
    {
        return false;
    }
    PSX_RECT rect = {};
    obj.VGetBoundingRect(&rect, 1);
    return RectInActiveCamera(rect, 0);
}

bool CoopRectInActiveCamera(PSX_RECT* pRect, s16 width)
{
    if (!CoopFreeRoam() || sActive.mCount == 0)
    {
        return gMap_507BA8.Rect_Location_Relative_To_Active_Camera_4448C0(pRect, width) == CameraPos::eCamCurrent_0;
    }
    if (!gMap_507BA8.field_D4_pPathData || Event_Get_417250(kEventDeathReset_4))
    {
        return false;
    }
    return RectInActiveCamera(*pRect, width);
}

FP_Point CoopCameraOffsetOf(FP xpos, FP ypos)
{
    const auto* pPath = gMap_507BA8.field_D4_pPathData;
    if (!CoopFreeRoam() || !pPath)
    {
        return *pScreenManager_4FF7C8->field_10_pCamPos;
    }
    const CameraCell cell = CameraCellOf(FP_GetExponent(xpos), FP_GetExponent(ypos), pPath->field_C_grid_width, pPath->field_E_grid_height);
    FP_Point offset = {};
    offset.field_0_x = FP_FromInteger(cell.mX * pPath->field_C_grid_width + 440);
    offset.field_4_y = FP_FromInteger(cell.mY * pPath->field_E_grid_height + 240);
    return offset;
}

bool CoopObjInCameraOf(FP obsX, FP obsY, BaseAnimatedWithPhysicsGameObject& obj)
{
    if (!CoopFreeRoam() || sActive.mCount == 0)
    {
        return obj.Is_In_Current_Camera_417CC0() == CameraPos::eCamCurrent_0;
    }
    const auto* pPath = gMap_507BA8.field_D4_pPathData;
    if (!pPath || Event_Get_417250(kEventDeathReset_4))
    {
        return false;
    }
    const CameraCell obsCell = CameraCellOf(FP_GetExponent(obsX), FP_GetExponent(obsY), pPath->field_C_grid_width, pPath->field_E_grid_height);
    if (!sActive.Contains(obsCell))
    {
        return false;
    }
    PSX_RECT rect = {};
    obj.VGetBoundingRect(&rect, 1);
    return RectInCellCamera(obsCell, rect, 0);
}

bool CoopSeesTarget(BaseAnimatedWithPhysicsGameObject& observer, BaseAnimatedWithPhysicsGameObject* pTarget, s16 width)
{
    if (!CoopInActiveCamera(observer.field_B2_lvl_number, observer.field_B0_path_number, observer.field_A8_xpos, observer.field_AC_ypos, width))
    {
        return false;
    }
    if (!CoopFreeRoam() || sActive.mCount == 0)
    {
        return true;
    }
    return pTarget && CoopObjInCameraOf(observer.field_A8_xpos, observer.field_AC_ypos, *pTarget);
}

BaseGameObject* CoopEventFromCellOf(s16 eventType, FP obsX, FP obsY)
{
    if (!CoopFreeRoam() || sActive.mCount == 0)
    {
        return Event_Get_417250(eventType);
    }
    for (u32 player = 0; player < CoopEventPlayerCount(); player++)
    {
        BaseGameObject* pObj = CoopEventGetForPlayer(player, eventType);
        if (pObj && pObj->field_6_flags.Get(BaseGameObject::eIsBaseAnimatedWithPhysicsObj_Bit5)
            && CoopObjInCameraOf(obsX, obsY, *static_cast<BaseAnimatedWithPhysicsGameObject*>(pObj)))
        {
            return pObj;
        }
    }
    return nullptr;
}

Camera* CoopCellResourceCamera(CameraCell cell)
{
    for (const ResourceCamera& rc : sResCams)
    {
        if (rc.mCamera && SameCameraCell(rc.mCell, cell))
        {
            return rc.mCamera;
        }
    }
    return nullptr;
}

void CoopCellsFreeAll()
{
    for (u32 i = 0; i < sBuilt.mCount; i++)
    {
        LOG_INFO("COOPCELL unload " << sBuilt.mCells[i].mX << " " << sBuilt.mCells[i].mY << " " << gnFrameCount_507670);
    }
    sBuilt = ActiveCells{};
    sRebuildPending = false;
    FreeResourceCameras(sResCams);
    sBuiltLevel = -1;
    sBuiltPath = -1;
}

void CoopUpdateActiveCells()
{
    if (!CoopFreeRoam() || !InGameLevel())
    {
        sActive = ActiveCells{};
        sActiveLevel = -1;
        sActivePath = -1;
        if (sBuilt.mCount > 0 || !sResCams.empty())
        {
            CoopCellsFreeAll();
        }
        return;
    }

    const s32 level = static_cast<s32>(gMap_507BA8.field_0_current_level);
    const s32 path = gMap_507BA8.field_2_current_path;
    if ((sBuilt.mCount > 0 || !sResCams.empty()) && (level != sBuiltLevel || path != sBuiltPath))
    {
        CoopCellsFreeAll(); // Rueckfall; normal raeumt GoTo_Camera_445050 schon beim Wechsel
    }
    sBuiltLevel = level;
    sBuiltPath = path;

    const ActiveCells before = (sActiveLevel == level && sActivePath == path) ? sActive : ActiveCells{};
    sActive = CollectActiveCells();
    sActiveLevel = level;
    sActivePath = path;
    LogSlotCells();

    // COOP: Zellen, die ohne Bildwechsel aus der Menge fallen, vor dem Freigeben ihrer Ressourcen abraeumen.
    const ActiveCells left = DiffCells(before, sActive).mUnload;
    if (left.mCount > 0)
    {
        ScreenChangeLeftCells(left);
    }

    const CameraCell camera = CoopCurrentCameraCell();
    ActiveCells wanted;
    for (u32 i = 0; i < sActive.mCount; i++)
    {
        if (!SameCameraCell(sActive.mCells[i], camera))
        {
            wanted.Add(sActive.mCells[i]);
        }
    }

    // COOP: Welt-Reset nach einem Tod (kEventDeathReset_4, sichtbar ab dem Frame nach dem Senden): die Objekte, die
    // darauf hoeren, sterben in ihrem Update, ihre Dtors setzen die TLV-Flags zurueck. Map baut nur die Kamerazelle
    // neu; die schon gebauten Zusatzzellen werden einmal neu bestueckt, sobald das Ereignis vorbei ist (Loader baut
    // nur TLVs ohne lebendes Objekt, Ueberlebende werden nicht verdoppelt).
    bool rebuild = false;
    if (Event_Get_417250(kEventDeathReset_4))
    {
        sRebuildPending = true;
    }
    else if (sRebuildPending)
    {
        sRebuildPending = false;
        rebuild = true;
    }

    const CellDiff diff = DiffCells(sBuilt, wanted);
    if (rebuild)
    {
        for (u32 i = 0; i < sBuilt.mCount; i++)
        {
            const CameraCell c = sBuilt.mCells[i];
            if (wanted.Contains(c))
            {
                LOG_INFO("COOPCELL rebuild " << c.mX << " " << c.mY << " " << gnFrameCount_507670);
                gMap_507BA8.Loader_446590(static_cast<s16>(c.mX), static_cast<s16>(c.mY), LoadMode::ConstructObject_0, TlvTypes::None_m1);
            }
        }
    }
    if (diff.mLoad.mCount == 0 && diff.mUnload.mCount == 0)
    {
        return;
    }

    for (u32 i = 0; i < diff.mUnload.mCount; i++)
    {
        LOG_INFO("COOPCELL unload " << diff.mUnload.mCells[i].mX << " " << diff.mUnload.mCells[i].mY << " " << gnFrameCount_507670);
    }
    sBuilt = wanted;
    RefreshResourceCameras();

    // Objekte erst bauen, wenn alle Ressourcen geladen sind. Den Baukontext setzt Loader_446590 selbst.
    for (u32 i = 0; i < diff.mLoad.mCount; i++)
    {
        const CameraCell c = diff.mLoad.mCells[i];
        LOG_INFO("COOPCELL load " << c.mX << " " << c.mY << " " << gnFrameCount_507670);
        gMap_507BA8.Loader_446590(static_cast<s16>(c.mX), static_cast<s16>(c.mY), LoadMode::ConstructObject_0, TlvTypes::None_m1);
        CoopCreateCellFG1s(CoopCellResourceCamera(c), c); // COOP: Vordergrund der Zelle (gezeichnet nur, wenn sie angezeigt wird)
    }
    loading_ticks_5076A4 = 0; // COOP: wie am Ende von GoTo_Camera_445050, sonst zeigt der naechste Wechsel sofort das Ladesymbol
}

CoopBuildContextScope::CoopBuildContextScope(Map& map, s16 camX, s16 camY, bool enabled)
    : mMap(map)
{
    if (!enabled || !map.field_D4_pPathData || (camX == map.field_20_camX_idx && camY == map.field_22_camY_idx))
    {
        return;
    }
    const s32 camera = CoopCameraNumberAt(CameraCell{camX, camY});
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
    map.field_20_camX_idx = camX;
    map.field_22_camY_idx = camY;
    map.field_4_current_camera = static_cast<s16>(camera);
    map.field_2C_camera_offset.field_0_x = FP_FromInteger(camX * map.field_D4_pPathData->field_C_grid_width + 440);
    map.field_2C_camera_offset.field_4_y = FP_FromInteger(camY * map.field_D4_pPathData->field_E_grid_height + 240);
}

CoopBuildContextScope::~CoopBuildContextScope()
{
    if (!mApplied)
    {
        return;
    }
    mMap.field_20_camX_idx = mCamX;
    mMap.field_22_camY_idx = mCamY;
    mMap.field_4_current_camera = mCamera;
    mMap.field_2C_camera_offset.field_0_x = mOffsetX;
    mMap.field_2C_camera_offset.field_4_y = mOffsetY;
}

} // namespace AO
