#pragma once

#include <cstddef>
#include <deque>
#include <optional>
#include <utility>

#include "../Types.hpp"
#include "DataHash.hpp"

// COOP: Zustandspruefsumme und Abgleich lokal gegen remote. Header-only und engine-frei.
namespace Netplay {

// Ganzzahlen gehen in Little-Endian ein. Zeiger bewusst nicht: die Adressen
// unterscheiden sich zwischen den Prozessen.
class StateHasher final
{
public:
    void AddU8(u8 v)
    {
        AddBytes(&v, 1);
    }

    void AddU16(u16 v)
    {
        AddLittleEndian(v, 2);
    }

    void AddU32(u32 v)
    {
        AddLittleEndian(v, 4);
    }

    void AddBytes(const void* p, size_t n)
    {
        mHash = Fnv1a64(static_cast<const u8*>(p), n, mHash);
    }

    u64 Value() const
    {
        return mHash;
    }

private:
    void AddLittleEndian(u32 v, u32 count)
    {
        for (u32 i = 0; i < count; ++i)
        {
            AddU8(static_cast<u8>(v >> (8 * i)));
        }
    }

    u64 mHash = Fnv1a64(nullptr, 0);
};

// interval kommt aus dem Netz: bei 0 wird nie geprueft.
inline bool IsChecksumFrame(u32 simFrame, u32 interval)
{
    return interval != 0 && simFrame % interval == 0;
}

// Sammelt Pruefsummen beider Seiten, bis zu einem Frame beide vorliegen.
// simFrame und h der Gegenstelle sind ungeprueft.
class ChecksumLedger final
{
public:
    static constexpr size_t kMaxPending = 256;

    void Local(u32 simFrame, u64 h)
    {
        Add(mLocal, mRemote, simFrame, h);
    }

    void Remote(u32 simFrame, u64 h)
    {
        Add(mRemote, mLocal, simFrame, h);
    }

    // Kleinster bisher als abweichend erkannter Frame.
    std::optional<u32> FirstMismatch() const
    {
        return mFirstMismatch;
    }

    // Offene Eintraege beider Seiten zusammen.
    size_t Pending() const
    {
        return mLocal.size() + mRemote.size();
    }

private:
    // In Ankunftsreihenfolge, der aelteste vorn.
    using Side = std::deque<std::pair<u32, u64>>;

    void Add(Side& own, Side& other, u32 simFrame, u64 h)
    {
        for (auto it = other.begin(); it != other.end(); ++it)
        {
            if (it->first == simFrame)
            {
                if (it->second != h && (!mFirstMismatch || simFrame < *mFirstMismatch))
                {
                    mFirstMismatch = simFrame;
                }
                other.erase(it);
                return;
            }
        }

        for (const auto& entry : own)
        {
            if (entry.first == simFrame)
            {
                return;
            }
        }

        if (own.size() == kMaxPending)
        {
            own.pop_front();
        }
        own.emplace_back(simFrame, h);
    }

    Side mLocal;
    Side mRemote;
    std::optional<u32> mFirstMismatch;
};

} // namespace Netplay
