#pragma once

#include <cstdio>
#include <deque>
#include <optional>
#include <string>
#include <utility>

#include "../Types.hpp"

// COOP: Logzeilen, Dateiname und Kopf des Desync-Berichts sowie das Gedaechtnis
// der letzten Pruefsummen (das Ledger verwirft beide Hashes beim Abgleich,
// task-5-review). Header-only und engine-free, damit netplay_unit_test es prueft.
namespace Netplay {

inline std::string HashHex(u64 h)
{
    char hex[17] = {};
    std::snprintf(hex, sizeof(hex), "%016llx", static_cast<unsigned long long>(h));
    return hex;
}

inline std::string ChecksumLine(u32 simFrame, u64 h)
{
    return "NETPLAY-CHECKSUM simFrame=" + std::to_string(simFrame) + " hash=" + HashHex(h);
}

// Die Zeile, die Scripts/netplay_localhost.ps1 -ExpectDesyncBy auswertet.
inline std::string DesyncLine(u32 simFrame)
{
    return "NETPLAY-DESYNC simFrame=" + std::to_string(simFrame);
}

inline std::string DesyncFileName(bool isHost, u32 simFrame)
{
    return std::string("netplay-desync-") + (isHost ? "host" : "guest") + "-" + std::to_string(simFrame) + ".log";
}

inline std::string DesyncBoxText(u32 simFrame, const std::string& file)
{
    return "Spielstand auseinandergelaufen (Frame " + std::to_string(simFrame) + "). Details: " + file;
}

// Kopf der Desync-Datei. haveDump: der Dump stammt von simFrame selbst; sonst
// folgt der Zustand an detectedAt.
inline std::string DesyncHeader(bool isHost, u32 simFrame, std::optional<u64> local, std::optional<u64> remote, u32 detectedAt, bool haveDump)
{
    auto hashText = [](std::optional<u64> h) {
        return h ? HashHex(*h) : std::string("unbekannt");
    };

    std::string out = DesyncLine(simFrame) + " role=" + (isHost ? "host" : "guest") + "\n";
    out += "local=" + hashText(local) + " remote=" + hashText(remote) + "\n";
    out += "detectedAtSimFrame=" + std::to_string(detectedAt) + "\n";
    if (haveDump)
    {
        out += "dump=simFrame " + std::to_string(simFrame) + "\n";
    }
    else
    {
        out += "dump=aktueller Zustand an simFrame " + std::to_string(detectedAt) + " (simFrame " + std::to_string(simFrame) + " nicht mehr gespeichert)\n";
    }
    return out;
}

// Die letzten kKeep Pruefsummen beider Seiten, lokal mit dem Dump desselben Frames.
// So vergleicht der Bericht beider Seiten denselben Frame, auch wenn die Abweichung
// erst einige Frames spaeter erkannt wird. Je Frame gilt der erste Wert.
class ChecksumHistory final
{
public:
    static constexpr size_t kKeep = 8;

    void Local(u32 simFrame, u64 h, std::string dump)
    {
        if (FindLocal(simFrame))
        {
            return;
        }
        if (mLocal.size() == kKeep)
        {
            mLocal.pop_front();
        }
        mLocal.push_back(LocalEntry{simFrame, h, std::move(dump)});
    }

    void Remote(u32 simFrame, u64 h)
    {
        if (RemoteHash(simFrame))
        {
            return;
        }
        if (mRemote.size() == kKeep)
        {
            mRemote.pop_front();
        }
        mRemote.emplace_back(simFrame, h);
    }

    std::optional<u64> LocalHash(u32 simFrame) const
    {
        const LocalEntry* e = FindLocal(simFrame);
        return e ? std::optional<u64>(e->hash) : std::nullopt;
    }

    std::optional<u64> RemoteHash(u32 simFrame) const
    {
        for (const auto& e : mRemote)
        {
            if (e.first == simFrame)
            {
                return e.second;
            }
        }
        return std::nullopt;
    }

    const std::string* LocalDump(u32 simFrame) const
    {
        const LocalEntry* e = FindLocal(simFrame);
        return e ? &e->dump : nullptr;
    }

private:
    struct LocalEntry
    {
        u32 simFrame;
        u64 hash;
        std::string dump;
    };

    const LocalEntry* FindLocal(u32 simFrame) const
    {
        for (const auto& e : mLocal)
        {
            if (e.simFrame == simFrame)
            {
                return &e;
            }
        }
        return nullptr;
    }

    std::deque<LocalEntry> mLocal;
    std::deque<std::pair<u32, u64>> mRemote;
};

} // namespace Netplay
