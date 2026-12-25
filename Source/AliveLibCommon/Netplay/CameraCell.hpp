#pragma once

#include "../Types.hpp"

// COOP: Kamerazelle (Rasterfeld eines Pfades) einer Weltposition. Header-only, engine-frei, zustandslos.
// Upstream steht der gesteuerte Held immer in der aktuellen Kamerazelle oder tritt gerade aus ihr heraus; alles,
// was an die geladene Kamera gebunden ist (TLV-Ressourcen wie ABESTONE.BAN, Kamerawechsel), verlaesst sich darauf.
// Im Coop kann ein Held beliebig weit weg von der Kamera stehen, daher pruefen die Aufrufer seine Zelle.
struct CameraCell final
{
    s32 mX = 0;
    s32 mY = 0;
};

// Zelle "keine": Rastergroesse <= 0 (kaputte Pfaddaten) oder keine Pfaddaten. Liegt nie in einer Kamerazelle,
// weil Kameraindizes nie negativ sind.
constexpr s32 kNoCameraCell = -2147483647 - 1;

// Abrunden statt Abschneiden: ein Held links vom oder ueber dem Pfad (negative Koordinate) liegt in Zelle -1.
constexpr s32 CameraCellFloorDiv(s32 value, s32 cellSize)
{
    if (cellSize <= 0)
    {
        return kNoCameraCell;
    }
    return value >= 0 ? value / cellSize : -((-value + cellSize - 1) / cellSize);
}

// x und y sind ganze Weltkoordinaten (FP_GetExponent), gridWidth/gridHeight die Rastergroesse aus den Pfaddaten.
constexpr CameraCell CameraCellOf(s32 x, s32 y, s32 gridWidth, s32 gridHeight)
{
    return CameraCell{CameraCellFloorDiv(x, gridWidth), CameraCellFloorDiv(y, gridHeight)};
}

constexpr bool SameCameraCell(CameraCell a, CameraCell b)
{
    return a.mX == b.mX && a.mY == b.mY;
}

// Darf ein Held (oder das Objekt, das ein Slot steuert: Elum, besessener Gegner) einen Kamerawechsel um einen Schritt
// ausloesen (BaseAliveGameObject::SetActiveCameraDelayedFromDir_401C90 und MapFollowMe_401D30)? Nur aus der aktuellen
// Kamerazelle. Upstream steht der Ausloeser dort immer: Is_In_Current_Camera_417CC0 meldet "oben/unten/links/rechts",
// sobald das Rechteck das Bild verlaesst (Bildrand = Zellenrand +120/+360 bzw. +256/+624), also noch innerhalb der
// Zelle. Weiter weg meldet es dieselbe Richtung ohne Abstandsgrenze, und der Wechsel versetzt den Ausloeser per
// VSetXSpawn/VSetYSpawn an den Bildrand der Zielzelle - ein Held zwei Zeilen ueber der Kamera "glitt" so in einen
// fremden Raum (Kamerapendel aus doppeltod-ursache.md), einer tief in der Zielzelle wuerde bis ~300 px versetzt.
constexpr bool HeroMayStepCamera(bool onActivePath, CameraCell hero, CameraCell camera)
{
    return onActivePath && SameCameraCell(hero, camera);
}

// Hochziehen an einer Kante in den Bildschirm darueber (Path_Hoist eOffScreen): Darf dieser Held dabei die Kamera
// mitnehmen? Map::SetActiveCameraDelayed_444CA0 sucht den Bildschirm ueber der KAMERA, nicht ueber dem Helden. Im freien
// Modus gilt das daher nur fuer den Kameraeigner in der Kamerazelle; jeder andere klettert ohne Kamerawechsel.
constexpr bool OffScreenHoistMovesCamera(bool freeRoam, bool isCameraOwner, CameraCell hero, CameraCell camera)
{
    return !freeRoam || (isCameraOwner && SameCameraCell(hero, camera));
}

// COOP: Rueckfall, damit die Kamera nicht auf einem leeren Raum festsitzt. Weil nur noch ein Held in der Kamerazelle
// ausloesen darf, bewegte sich die Kamera nie mehr, sobald keiner mehr darin steht (Respawn neben einem Partner
// ausserhalb, Aufzug ohne Kamerawechsel, beide in anderen Zeilen) - PullAlong braucht einen Anker im Bild.
// Steht laenger als kCameraFallbackFrames kein steuernder Slot in der Kamerazelle, springt die Kamera auf die Zelle
// des ersten Slots (= Kameraeigner, SelectCameraOwnerSlot), dessen Zelle eine Kamera hat. Kein Versatz eines Helden;
// danach zieht PullAlong den anderen wie nach jedem Kamerawechsel nach.
constexpr s32 kCameraFallbackFrames = 60;

struct CameraFallbackSlot final
{
    bool mDriving = false;       // aktiver Slot, sein gesteuertes Objekt steht auf dem aktiven Pfad
    CameraCell mCell = {};       // Zelle des gesteuerten Objekts
    bool mCellHasCamera = false; // die Zelle hat im Pfad eine Kamera
};

struct CameraFallbackResult final
{
    s32 mCounter = 0;     // neuer Stand des Zaehlers "Frames ohne Slot in der Kamerazelle"
    s32 mTargetSlot = -1; // Slot, auf dessen Zelle die Kamera jetzt gesetzt wird, sonst -1
};

// Der Zaehler zaehlt nur zusammenhaengende Frames. Ruft niemand den Rueckfall (Eigner gestrandet, niemand aktiv),
// verfaellt der alte Stand, statt nach der Luecke sofort auszuloesen. Frames sind gnFrameCount (Simulationszustand).
constexpr s32 CameraFallbackCounterAfterGap(s32 counter, u32 lastFrame, u32 nowFrame)
{
    return nowFrame == lastFrame + 1u ? counter : 0;
}

// blocked: Kamerawechsel laeuft, Stein/Respawn/Possession in Arbeit - dann ruht der Rueckfall und der Zaehler beginnt neu.
inline CameraFallbackResult StepCameraFallback(const CameraFallbackSlot* pSlots, u32 count, CameraCell camera, bool blocked, s32 counter)
{
    CameraFallbackResult result;
    if (blocked)
    {
        return result;
    }
    bool anyDriving = false;
    for (u32 i = 0; i < count; i++)
    {
        if (pSlots[i].mDriving)
        {
            anyDriving = true;
            if (SameCameraCell(pSlots[i].mCell, camera))
            {
                return result;
            }
        }
    }
    if (!anyDriving)
    {
        return result;
    }
    result.mCounter = counter + 1;
    if (result.mCounter < kCameraFallbackFrames)
    {
        return result;
    }
    result.mCounter = 0;
    for (u32 i = 0; i < count; i++)
    {
        if (pSlots[i].mDriving && pSlots[i].mCellHasCamera)
        {
            result.mTargetSlot = static_cast<s32>(i);
            return result;
        }
    }
    return result;
}

// Darf ein Held einen Stein (Hand-, Film-, Glocken-, Demostein) benutzen? Nur in der aktuellen Kamerazelle:
// die Ressourcen des Steins (ABESTONE.BAN u. a.) laedt die Fabrik nur mit der Kamera, in deren Zelle sein TLV liegt.
constexpr bool HeroMayUseStone(bool onActivePath, CameraCell hero, CameraCell camera)
{
    return onActivePath && SameCameraCell(hero, camera);
}
