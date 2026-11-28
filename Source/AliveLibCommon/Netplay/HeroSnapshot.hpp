#pragma once

#include "../Types.hpp"

// COOP: Schlanker Schnappschuss eines einzelnen Helden am Pruefpunkt. Ersetzt fuer den
// Coop-Respawn den SaveData-Pfad, der den gesamten Levelzustand enthaelt und beim Tod eines
// Helden den Fortschritt des anderen mitzuruecksetzen wuerde.
//
// POD, nur Skalare, keine Zeiger, keine Engine-Typen: FP wird als roher fpValue gefuehrt,
// PSX_Point in X und Y zerlegt, LevelIds als zugrunde liegender s16. Die Umrechnung macht
// CoopState auf der Engine-Seite. Die Member sind nach Groesse sortiert, damit keine
// Fuellbytes entstehen (der memcmp-Test setzt das voraus).
struct HeroSnapshot final
{
    s32 mXPos;
    s32 mYPos;
    s32 mVelX;
    s32 mVelY;
    s32 mSpriteScale;
    s32 mLastLineYPos;
    s32 mHealth; // wird beim Wiederherstellen NICHT gelesen: Upstream-Wert 1 hat Vorrang
    s16 mCurrentMotion;
    s16 mNextMotion;
    s16 mPreviousMotion;
    s16 mShot; // Abe::field_106_shot; wird beim Wiederherstellen NICHT gelesen: Upstream-Wert 0 hat Vorrang
    s16 mZoneTopLeftX;
    s16 mZoneTopLeftY;
    s16 mZoneBottomRightX;
    s16 mZoneBottomRightY;
    s16 mSavedCamera;
    s16 mSavedPath;
    s16 mSavedLevel;
    s8 mThrowableCount;
    bool mValid;
};
static_assert(sizeof(HeroSnapshot) == 52, "HeroSnapshot darf keine Fuellbytes enthalten");
