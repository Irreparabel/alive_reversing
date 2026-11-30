#pragma once

#include "../Types.hpp"

// COOP: Zielauswahl der Gegner-KI im lokalen Zwei-Spieler-Coop. Header-only und
// engine-frei, damit netplay_unit_test sie ohne Engine-Bibliothek prueft.
// Position in ganzen Weltkoordinaten (FP_GetExponent), damit hier keine
// Gleitkommaarithmetik und kein FP-Typ gebraucht wird.
struct HeroPos
{
    s32 mX;
    s32 mY;
    bool mAlive;
};

// COOP: Index des naechsten lebenden Helden zu (queryX, queryY); -1, wenn keiner lebt.
// Deterministisch: quadrierte Distanz in s64 (keine Wurzel, kein Ueberlauf, kein
// Gleitkomma) und lineare Vorwaertssuche mit '<'. Weil '<' bei Gleichstand nicht
// uebernimmt, gewinnt der zuerst gepruefte, also der kleinere Index; der Tiebreaker
// ist damit fest und unabhaengig davon, in welcher Reihenfolge die Helden stehen.
inline s32 SelectNearestHero(const HeroPos* pHeroes, u32 count, s32 queryX, s32 queryY)
{
    s32 nearest = -1;
    s64 nearestDistSq = 0;

    for (u32 i = 0; i < count; i++)
    {
        if (!pHeroes[i].mAlive)
        {
            continue;
        }

        const s64 dx = static_cast<s64>(pHeroes[i].mX) - static_cast<s64>(queryX);
        const s64 dy = static_cast<s64>(pHeroes[i].mY) - static_cast<s64>(queryY);
        const s64 distSq = (dx * dx) + (dy * dy);

        if (nearest < 0 || distSq < nearestDistSq)
        {
            nearest = static_cast<s32>(i);
            nearestDistSq = distSq;
        }
    }

    return nearest;
}
