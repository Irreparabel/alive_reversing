#pragma once

#include <array>

#include "../Types.hpp"

// COOP: Puffert pro Frame genau einen Lesevorgang je Eingabequelle (Spec 5.2.2).
// Input_IsVKPressed_4EDD40 loescht das Pressed-Bit beim Lesen (Spec 3.3); ein
// zweiter Lesevorgang im selben Frame wuerde Eingaben verschlucken. Header-only
// und engine-frei, damit netplay_unit_test ihn ohne Engine-Bibliothek prueft.
class InputSourceCache final
{
public:
    static constexpr u32 kSourceCount = 2;

    // Oeffnet einen Frame: alle Quellen gelten wieder als ungelesen.
    void BeginFrame()
    {
        mFresh.fill(false);
        mFrameOpen = true;
    }

    // Liest die Quelle hoechstens einmal pro Frame, danach kommt der Puffer.
    // Ist kein Frame offen oder der Index ungueltig, wird nicht gelesen und 0 geliefert.
    u32 Read(u32 sourceIdx, u32 (*pReadFn)())
    {
        if (!mFrameOpen || sourceIdx >= kSourceCount)
        {
            return 0;
        }
        if (!mFresh[sourceIdx])
        {
            mValues[sourceIdx] = pReadFn();
            mFresh[sourceIdx] = true;
            ++mReadCounts[sourceIdx];
        }
        return mValues[sourceIdx];
    }

    // Nur fuer Tests: wie oft die Quelle wirklich gelesen wurde.
    u32 ReadCount(u32 sourceIdx) const
    {
        return sourceIdx < kSourceCount ? mReadCounts[sourceIdx] : 0;
    }

private:
    std::array<u32, kSourceCount> mValues{};
    std::array<bool, kSourceCount> mFresh{};
    std::array<u32, kSourceCount> mReadCounts{};
    bool mFrameOpen = false;
};
