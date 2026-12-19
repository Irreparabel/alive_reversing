#include "stdafx_ao.h"
// COOP: Zusatzzellen im freien Modus, siehe CoopCells.hpp.
#include "CoopCells.hpp"

#include <vector>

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

ActiveCells CollectActiveCells()
{
    ActiveCells cells; // nur die Slot-Zellen; die Kamerazelle setzt ActiveCellsWithCamera davor
    const u32 activeMask = CoopActiveSlotMask();
    // Slot-Reihenfolge auf beiden PCs gleich: nie der lokale Spieler zuerst.
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        Abe* pHero = Coop().mPlayers.HeroAt(slot);
        if (!pHero || !(activeMask & (1u << slot)))
        {
            continue;
        }
        if (CoopOnActivePath(*pHero))
        {
            AddIfCamera(cells, CoopCellOf(*pHero));
        }
        BaseAliveGameObject* pControlled = CoopControlled(slot);
        if (pControlled && pControlled != static_cast<BaseAliveGameObject*>(pHero) && CoopOnActivePath(*pControlled))
        {
            AddIfCamera(cells, CoopCellOf(*pControlled));
        }
    }
    // COOP: Kamerazelle zuerst, damit ein Ueberlauf sie nie verdraengt.
    return ActiveCellsWithCamera(CoopCurrentCameraCell(), cells.mCells, cells.mCount);
}

} // namespace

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

void CoopCellsFreeAll()
{
    for (u32 i = 0; i < sBuilt.mCount; i++)
    {
        LOG_INFO("COOPCELL unload " << sBuilt.mCells[i].mX << " " << sBuilt.mCells[i].mY << " " << gnFrameCount_507670);
    }
    sBuilt = ActiveCells{};
    FreeResourceCameras(sResCams);
    sBuiltLevel = -1;
    sBuiltPath = -1;
}

void CoopUpdateActiveCells()
{
    if (!CoopFreeRoam() || !InGameLevel())
    {
        sActive = ActiveCells{};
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

    sActive = CollectActiveCells();

    const CameraCell camera = CoopCurrentCameraCell();
    ActiveCells wanted;
    for (u32 i = 0; i < sActive.mCount; i++)
    {
        if (!SameCameraCell(sActive.mCells[i], camera))
        {
            wanted.Add(sActive.mCells[i]);
        }
    }

    const CellDiff diff = DiffCells(sBuilt, wanted);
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
