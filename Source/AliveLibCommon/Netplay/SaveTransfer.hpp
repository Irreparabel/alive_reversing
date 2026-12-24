#pragma once

#include <algorithm>
#include <cstring>
#include <vector>

#include "Protocol.hpp"

// COOP: Spielstand vom Host zum Gast, in Stuecken ueber den geordneten Kanal. Header-only und engine-frei.
namespace Netplay {

constexpr size_t kSaveSize = 0x2000; // AO::SaveData
constexpr size_t kSaveChunkCount = (kSaveSize + kSaveChunkSize - 1) / kSaveChunkSize;

inline std::vector<SaveChunk> SplitSave(const u8* data, size_t len)
{
    std::vector<SaveChunk> chunks;
    for (size_t pos = 0; pos < len; pos += kSaveChunkSize)
    {
        SaveChunk c{};
        c.index = static_cast<u16>(chunks.size());
        std::memcpy(c.data.data(), data + pos, std::min(kSaveChunkSize, len - pos));
        chunks.push_back(c);
    }
    return chunks;
}

class SaveAssembler final
{
public:
    // false bei Luecke oder Ueberzahl. Teil 0 beginnt immer von vorn.
    bool Add(const SaveChunk& c)
    {
        if (c.index == 0)
        {
            Clear();
        }
        if (c.index != mNext || mNext >= kSaveChunkCount)
        {
            return false;
        }
        const size_t pos = mNext * kSaveChunkSize;
        std::memcpy(mData.data() + pos, c.data.data(), std::min(kSaveChunkSize, kSaveSize - pos));
        ++mNext;
        return true;
    }

    bool Complete() const
    {
        return mNext == kSaveChunkCount;
    }

    const std::vector<u8>& Data() const
    {
        return mData;
    }

    void Clear()
    {
        mNext = 0;
        mData.assign(kSaveSize, 0);
    }

private:
    size_t mNext = 0;
    std::vector<u8> mData = std::vector<u8>(kSaveSize, 0);
};

} // namespace Netplay
