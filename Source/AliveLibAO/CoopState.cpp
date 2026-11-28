#include "stdafx_ao.h"
#include "CoopState.hpp"
#include "Abe.hpp"
#include "stdlib.hpp"

namespace AO {

CoopState& Coop()
{
    static CoopState sCoop;
    return sCoop;
}

// Abe 2 steht um diesen Versatz neben Abe 1, damit beide nicht deckungsgleich starten.
static constexpr s32 kSecondHeroOffsetX = 24;

static constexpr u32 kFirstHeroPad = 0;  // Tastatur
static constexpr u32 kSecondHeroPad = 1; // Gamepad
static constexpr s32 kFirstHeroSlot = 0;
static constexpr s32 kSecondHeroSlot = 1;

Abe* CoopSpawnSecondHero(FP xpos, FP ypos)
{
    if (Coop().mPlayers.HeroAt(kSecondHeroSlot))
    {
        return nullptr;
    }

    Abe* pAbe = ao_new<Abe>();
    if (!pAbe)
    {
        return nullptr;
    }

    pAbe->ctor_420770(55888, 85, 57, 55);
    pAbe->field_A8_xpos = xpos;
    pAbe->field_AC_ypos = ypos;

    if (!Coop().mPlayers.Register(pAbe, kSecondHeroPad) || Coop().mPlayers.SlotOf(pAbe) != kSecondHeroSlot)
    {
        // Slot 0 war nicht belegt oder kein Slot frei: kein halb registrierter Held.
        Coop().mPlayers.Unregister(pAbe);
        pAbe->field_6_flags.Set(BaseGameObject::eDead_Bit3);
        return nullptr;
    }
    CoopSetBorderIntent(kSecondHeroSlot, 0); // Register loescht die Grenzabsicht des Slots
    return pAbe;
}

void CoopSetUpHeroes(Abe* pFirstHero, FP xpos, FP ypos)
{
    if (!Coop().mPlayers.Register(pFirstHero, kFirstHeroPad))
    {
        return;
    }
    CoopSetBorderIntent(kFirstHeroSlot, 0); // Register loescht die Grenzabsicht des Slots
    CoopSpawnSecondHero(xpos + FP_FromInteger(kSecondHeroOffsetX), ypos);
}

u32 CoopActiveSlotMask()
{
    u32 mask = 0;
    for (u32 slot = 0; slot < kMaxCoopPlayers; slot++)
    {
        Abe* pHero = Coop().mPlayers.HeroAt(slot);
        if (pHero && !pHero->field_6_flags.Get(BaseGameObject::eDead_Bit3))
        {
            mask |= (1u << slot);
        }
    }
    return mask;
}

void CoopSetBorderIntent(u32 slot, s32 dir)
{
    if (slot < kMaxCoopPlayers)
    {
        Coop().mBorderIntent[slot] = dir;
    }
}

s32 CoopBorderIntent(u32 slot)
{
    return slot < kMaxCoopPlayers ? Coop().mBorderIntent[slot] : 0;
}

CoopHeroTintScope::CoopHeroTintScope(Abe& abe)
    : mAbe(abe)
    , mR(abe.field_C0_r)
    , mG(abe.field_C2_g)
    , mB(abe.field_C4_b)
{
    if (Coop().mPlayers.SlotOf(&abe) == kSecondHeroSlot)
    {
        // Rot bleibt, Gruen und Blau werden halbiert: Abe 2 wirkt rot.
        mAbe.field_C2_g = static_cast<s16>(mG / 2);
        mAbe.field_C4_b = static_cast<s16>(mB / 2);
        mApplied = true;
    }
}

CoopHeroTintScope::~CoopHeroTintScope()
{
    if (mApplied)
    {
        mAbe.field_C0_r = mR;
        mAbe.field_C2_g = mG;
        mAbe.field_C4_b = mB;
    }
}

} // namespace AO
