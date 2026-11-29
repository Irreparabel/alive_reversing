#pragma once

#include "../Types.hpp"

// COOP: Einhalter-Sperre. Genau ein Spieler haelt sie zur Zeit; wer zuerst nimmt, behaelt sie.
// Engine-frei. Reglementiert nur, WER eine einwertige Engine-Zuweisung (Possession, Elum) setzen
// darf, damit sControlledCharacter_50767C einwertig bleiben kann.
class ExclusiveLock final
{
public:
    // Gelingt, wenn die Sperre frei ist oder schon von diesem Spieler gehalten wird.
    bool TryAcquire(u32 player)
    {
        if (mHolder == -1 || mHolder == static_cast<s32>(player))
        {
            mHolder = static_cast<s32>(player);
            return true;
        }
        return false;
    }

    // Wirkt nur fuer den Halter; jeder andere Aufruf aendert nichts.
    void Release(u32 player)
    {
        if (mHolder == static_cast<s32>(player))
        {
            mHolder = -1;
        }
    }

    // Gibt die Sperre unabhaengig vom Halter frei (Halter stirbt oder wird zerstoert).
    void ForceRelease()
    {
        mHolder = -1;
    }

    // -1 = frei
    s32 Holder() const
    {
        return mHolder;
    }

    bool IsHeldBy(u32 player) const
    {
        return mHolder == static_cast<s32>(player);
    }

private:
    s32 mHolder{-1};
};
