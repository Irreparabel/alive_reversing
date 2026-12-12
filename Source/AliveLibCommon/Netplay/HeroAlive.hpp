#pragma once

// COOP: Wann ist ein Held "aktiv" (Ziel der Gegner-KI, Anker beim Nachziehen, Ausloeser von Bodenschaltern)?
// Header-only und engine-frei. Nur "nicht zerstoert" reichte nicht: ein Abe laeuft nach dem Tod ueber
// Motion_61_Respawn zurueck ins Leben, das Zerstoert-Bit kommt nie, und waehrend Todesanimation und Respawn
// (dort steht er mit Gesundheit 1 unsichtbar am Pruefpunkt) ist er weder Ziel noch Ausloeser.
constexpr bool IsHeroActive(bool destroyed, bool healthPositive, bool inRespawnMotion)
{
    return !destroyed && healthPositive && !inRespawnMotion;
}
