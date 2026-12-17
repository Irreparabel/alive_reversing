#pragma once

#include <vector>

#include "../Types.hpp"

// COOP: Eingabepuffer des Lockstep. Header-only und engine-frei.
namespace Netplay {

struct FramePads
{
    u32 pad[2];
};

// Je Frame ein Pad pro Slot. Das lokale Pad gilt erst delay Frames spaeter,
// die Frames 0..delay-1 sind auf beiden Slots mit 0 vorbelegt.
class Lockstep final
{
public:
    static constexpr u32 kWindow = 64;

    // localSlot 0 oder 1, delay 1..10. Andere Werte werden begrenzt,
    // damit nie ausserhalb des Puffers geschrieben wird.
    Lockstep(u32 localSlot, u32 delay)
        : mLocalSlot(localSlot & 1)
        , mDelay(delay < 1 ? 1 : (delay > 10 ? 10 : delay))
        , mRing(mDelay + kWindow + 1)
    {
        for (u32 frame = 0; frame < mDelay; ++frame)
        {
            Store(frame, 0, 0);
            Store(frame, 1, 0);
        }
    }

    // Genau ein Aufruf pro Takt. Liefert die Framenummer, unter der pad versendet wird.
    // Ein zweiter Aufruf vor dem naechsten Consume aendert nichts: Das zuerst geplante
    // (und schon versendete) Pad bleibt gueltig, sonst laufen beide Seiten auseinander.
    u32 ScheduleLocal(u32 pad)
    {
        const u32 frame = mCurrent + mDelay;
        if (!At(frame).used[mLocalSlot])
        {
            Store(frame, mLocalSlot, pad);
        }
        return frame;
    }

    // frame und pad kommen ungeprueft aus dem Netz.
    // false: Frame schon belegt, vergangen oder hinter Current() + delay + kWindow.
    bool OnRemote(u32 frame, u32 pad)
    {
        if (frame < mCurrent || frame - mCurrent > mDelay + kWindow)
        {
            return false;
        }

        const u32 slot = mLocalSlot ^ 1;
        if (At(frame).used[slot])
        {
            return false;
        }

        Store(frame, slot, pad);
        return true;
    }

    bool Ready() const
    {
        const Entry& e = mRing[mCurrent % mRing.size()];
        return e.used[0] && e.used[1];
    }

    // Nur wenn Ready(); sonst leere Pads, und Current() bleibt stehen.
    FramePads Consume()
    {
        if (!Ready())
        {
            return {};
        }

        Entry& e = At(mCurrent);
        const FramePads pads = e.pads;
        e = {};
        ++mCurrent;
        return pads;
    }

    u32 Current() const
    {
        return mCurrent;
    }

private:
    struct Entry
    {
        FramePads pads;
        bool used[2];
    };

    // Die Frames Current()..Current() + delay + kWindow belegen lauter verschiedene Eintraege.
    Entry& At(u32 frame)
    {
        return mRing[frame % mRing.size()];
    }

    void Store(u32 frame, u32 slot, u32 pad)
    {
        Entry& e = At(frame);
        e.pads.pad[slot] = pad;
        e.used[slot] = true;
    }

    u32 mLocalSlot;
    u32 mDelay;
    u32 mCurrent = 0;
    std::vector<Entry> mRing;
};

} // namespace Netplay
