#pragma once

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "../Types.hpp"

// COOP: FNV-1a-64 ueber die laufende Exe und die Spieldaten fuer den Handshake.
// Header-only und engine-frei. 0 bedeutet "nicht lesbar".
namespace Netplay {

inline u64 Fnv1a64(const u8* p, size_t n, u64 seed = 0xcbf29ce484222325ull)
{
    u64 hash = seed;
    for (size_t i = 0; i < n; ++i)
    {
        hash ^= p[i];
        hash *= 0x100000001b3ull;
    }
    return hash;
}

namespace Detail {

// Haengt den Dateiinhalt an hash an und zaehlt die gelesenen Bytes. false bei Lesefehler.
inline bool HashFileContent(const std::filesystem::path& p, u64& hash, u64& size)
{
    std::ifstream file(p, std::ios::binary);
    if (!file)
    {
        return false;
    }

    std::vector<char> block(64 * 1024);
    size = 0;
    while (file)
    {
        file.read(block.data(), static_cast<std::streamsize>(block.size()));
        const auto got = static_cast<size_t>(file.gcount());
        hash = Fnv1a64(reinterpret_cast<const u8*>(block.data()), got, hash);
        size += got;
    }

    return file.eof() && !file.bad();
}

inline std::string AsciiLower(std::string s)
{
    for (char& c : s)
    {
        if (c >= 'A' && c <= 'Z')
        {
            c = static_cast<char>(c - 'A' + 'a');
        }
    }
    return s;
}

} // namespace Detail

inline u64 HashFile(const std::filesystem::path& p)
{
    u64 hash = Fnv1a64(nullptr, 0);
    u64 size = 0;
    return Detail::HashFileContent(p, hash, size) ? hash : 0;
}

// Jede *.lvl direkt in dir, nach kleingeschriebenem Namen sortiert; je Datei Name, Inhalt, Groesse.
// 0 auch dann, wenn dir keine einzige .lvl enthaelt.
inline u64 HashGameData(const std::filesystem::path& dir)
{
    std::vector<std::pair<std::string, std::filesystem::path>> files;

    std::error_code ec;
    for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
    {
        // u8string: string() wirft unter Windows bei Zeichen ausserhalb der Codepage.
        const auto name = Detail::AsciiLower(it->path().filename().u8string());
        std::error_code typeEc;
        if (name.size() >= 4 && name.compare(name.size() - 4, 4, ".lvl") == 0 && !it->is_directory(typeEc))
        {
            files.emplace_back(name, it->path());
        }
    }

    if (ec || files.empty())
    {
        return 0;
    }

    std::sort(files.begin(), files.end());

    u64 hash = Fnv1a64(nullptr, 0);
    for (const auto& [name, path] : files)
    {
        // Mit Nullbyte, damit Name und Inhalt getrennt bleiben.
        hash = Fnv1a64(reinterpret_cast<const u8*>(name.c_str()), name.size() + 1, hash);

        u64 size = 0;
        if (!Detail::HashFileContent(path, hash, size))
        {
            return 0;
        }

        u8 sizeBytes[8] = {};
        for (int i = 0; i < 8; ++i)
        {
            sizeBytes[i] = static_cast<u8>(size >> (8 * i));
        }
        hash = Fnv1a64(sizeBytes, sizeof(sizeBytes), hash);
    }

    return hash;
}

} // namespace Netplay
