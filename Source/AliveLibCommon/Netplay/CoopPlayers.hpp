#pragma once

#include <array>

#include "../Types.hpp"

// COOP: Spielertabelle des lokalen Zwei-Spieler-Coop. Header-only und
// engine-frei, damit netplay_unit_test sie ohne Engine-Bibliothek prueft.
constexpr u32 kMaxCoopPlayers = 2;

template <class THero, u32 kMaxPlayers = kMaxCoopPlayers>
class CoopPlayers final
{
public:
    // Ein Slot ist frei, wenn mHero == THero{}.
    // Liefert false, wenn kein Slot frei ist oder der Held schon registriert ist.
    constexpr bool Register(THero hero, u32 padIdx)
    {
        if (hero == THero{} || SlotOf(hero) >= 0)
        {
            return false;
        }
        for (Slot& slot : mSlots)
        {
            if (slot.mHero == THero{})
            {
                slot.mHero = hero;
                slot.mPadIdx = padIdx;
                return true;
            }
        }
        return false;
    }

    constexpr void Unregister(THero hero)
    {
        const s32 idx = SlotOf(hero);
        if (idx >= 0)
        {
            mSlots[static_cast<u32>(idx)] = Slot{};
        }
    }

    // -1, wenn der Held nicht registriert ist.
    constexpr s32 SlotOf(THero hero) const
    {
        if (hero == THero{})
        {
            return -1;
        }
        for (u32 i = 0; i < kMaxPlayers; i++)
        {
            if (mSlots[i].mHero == hero)
            {
                return static_cast<s32>(i);
            }
        }
        return -1;
    }

    // THero{} (nullptr), wenn der Slot leer oder ausserhalb des Bereichs ist.
    constexpr THero HeroAt(u32 slot) const
    {
        return slot < kMaxPlayers ? mSlots[slot].mHero : THero{};
    }

    constexpr u32 PadIndexAt(u32 slot) const
    {
        return slot < kMaxPlayers ? mSlots[slot].mPadIdx : 0u;
    }

    constexpr u32 Count() const
    {
        u32 count = 0;
        for (const Slot& slot : mSlots)
        {
            if (slot.mHero != THero{})
            {
                count++;
            }
        }
        return count;
    }

    constexpr void Clear()
    {
        mSlots = {};
    }

private:
    struct Slot
    {
        THero mHero{};
        u32 mPadIdx{};
    };

    std::array<Slot, kMaxPlayers> mSlots{};
};
