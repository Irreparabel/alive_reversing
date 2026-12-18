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

// Tasten der festen Bot-Folgen (AE-Eingabebits, vom Aufrufer, damit der Header engine-frei bleibt).
struct BotKeys
{
    u32 pause;
    u32 confirm;
    u32 up;
};

// Feste Tastenfolgen fuer Testlaeufe; frame ist der Lockstep-Frame, in dem das Pad wirkt (mit
// Eingabeverzoegerung). Jede Taste zwei Takte (eine Flanke), dazwischen Stillstand, damit zufaellige
// Tasten das Menue nicht bedienen. true, wenn pad ersetzt wurde; 0 heisst jeweils aus.
//   -netbot_pause_at=F: Pause in F, F+1; Fortsetzen in F+120, F+121.
//   -netbot_quit_at=F:  Pause in F, F+1; Up (Continue -> Quit) in F+30, F+31; Bestaetigen in F+60, F+61
//                       (Seite "Quit"), noch einmal in F+90, F+91 (Hauptmenue). Danach Stillstand bis zum
//                       Sitzungsende. Geht vor -netbot_pause_at.
inline bool BotScriptPad(u32 frame, u32 pauseAt, u32 quitAt, const BotKeys& keys, u32& pad)
{
    if (quitAt != 0 && frame >= quitAt)
    {
        const u32 d = frame - quitAt;
        if (d < 2)
        {
            pad = keys.pause;
        }
        else if (d >= 30 && d < 32)
        {
            pad = keys.up;
        }
        else if ((d >= 60 && d < 62) || (d >= 90 && d < 92))
        {
            pad = keys.confirm;
        }
        else
        {
            pad = 0;
        }
        return true;
    }

    if (pauseAt != 0 && frame >= pauseAt && frame < pauseAt + 122)
    {
        const u32 d = frame - pauseAt;
        pad = d < 2 ? keys.pause : (d >= 120 ? keys.confirm : 0u);
        return true;
    }
    return false;
}

} // namespace Netplay
