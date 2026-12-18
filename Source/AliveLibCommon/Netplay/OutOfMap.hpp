#pragma once

#include "../Types.hpp"

// COOP: Ist ein Held unter den Boden seines Pfades gefallen? Header-only und engine-frei.
// Upstream kennt keinen Tod ausserhalb der Karte: Unter dem Pfad gibt es weder Linien noch TLVs (auch keine
// Todesgrube), ein Held dort faellt ewig mit voller Gesundheit. Im Coop ist das ein Stillstand: der Fallende
// gilt als lebender Partner, ein toter Held kommt per RespawnPlan::eJoinPartner neben ihm ins Nichts zurueck,
// und keiner stirbt je wieder, also laedt auch nie der Pruefpunkt. Der Aufrufer behandelt den Fall wie eine
// Todesgrube.
// yPos und mapBottom sind ganze Weltkoordinaten (FP_GetExponent bzw. Map::Get_map_size_444870).
constexpr bool HeroFellOutOfMap(s32 yPos, s32 mapBottom, bool onActivePath, bool alive, bool onLine, bool respawning)
{
    return onActivePath && alive && !onLine && !respawning && yPos > mapBottom;
}
