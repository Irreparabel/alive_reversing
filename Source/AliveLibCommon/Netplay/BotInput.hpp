#pragma once

#include "../Types.hpp"

// COOP: Zufallseingabe fuer Testlaeufe (-netbot=SEED). Header-only und engine-frei.
// Eigener LCG, nicht der Spiel-RNG: Der Bot darf den Spielzustand nie beeinflussen.
namespace Netplay {

class BotInput final
{
public:
    // Die Bits 0..3 sind in der AE-Eingabe Up, Down, Left, Right (Input.hpp); alle anderen
    // erlaubten Bits sind Aktionsbits. Eine Kombination hat hoechstens eine Richtung (damit nie
    // Up|Down oder Left|Right) und hoechstens ein Aktionsbit.
    static constexpr u32 kDirMask = 0xFu;

    BotInput(u32 seed, u32 allowedMask)
        : mState(seed * 2654435761u + 0x9E3779B9u)
        , mMask(allowedMask)
    {
        Roll(); // der Seed wirkt schon auf die erste Kombination
    }

    // Genau ein Aufruf je Takt. Jede Kombination haelt 10 bis 60 Aufrufe.
    u32 Next()
    {
        if (mRemaining == 0)
        {
            Roll();
        }
        --mRemaining;
        return mCurrent;
    }

private:
    u32 Step()
    {
        mState = mState * 1664525u + 1013904223u;
        return mState >> 8; // die oberen Bits eines LCG streuen besser
    }

    // Index n-ter gesetzter Bit von bits (n < Anzahl gesetzter Bits).
    static u32 NthBit(u32 bits, u32 n)
    {
        for (u32 b = 0; b < 32; ++b)
        {
            if (bits & (1u << b))
            {
                if (n == 0)
                {
                    return 1u << b;
                }
                --n;
            }
        }
        return 0;
    }

    static u32 Count(u32 v)
    {
        u32 n = 0;
        for (; v; v &= v - 1)
        {
            ++n;
        }
        return n;
    }

    void Roll()
    {
        const u32 dirs = mMask & kDirMask;
        const u32 acts = mMask & ~kDirMask;
        const u32 nd = Count(dirs);
        const u32 na = Count(acts);

        // Je eine zusaetzliche Auswahl "keine".
        const u32 d = Step() % (nd + 1);
        const u32 a = Step() % (na + 1);
        mCurrent = (d < nd ? NthBit(dirs, d) : 0u) | (a < na ? NthBit(acts, a) : 0u);
        mRemaining = 10 + Step() % 51;
    }

    u32 mState;
    u32 mMask;
    u32 mCurrent = 0;
    u32 mRemaining = 0;
};

} // namespace Netplay
