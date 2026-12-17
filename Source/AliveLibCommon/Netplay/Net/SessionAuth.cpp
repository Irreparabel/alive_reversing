#include "SessionAuth.hpp"

#include <cctype>

#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>
    #include <bcrypt.h>
#else
    #include <cstdio>
    #include "Sha256Portable.hpp"
#endif

// COOP: siehe SessionAuth.hpp.
namespace Netplay {

#if defined(_WIN32)

bool OsRandom(u8* out, size_t len)
{
    if (len > 0xFFFFFFFFu)
    {
        return false;
    }
    return BCRYPT_SUCCESS(BCryptGenRandom(nullptr, out, static_cast<ULONG>(len), BCRYPT_USE_SYSTEM_PREFERRED_RNG));
}

bool HmacSha256(const u8* key, size_t keyLen, const u8* data, size_t dataLen, Mac& out)
{
    if (keyLen > 0xFFFFFFFFu || dataLen > 0xFFFFFFFFu)
    {
        return false;
    }

    BCRYPT_ALG_HANDLE alg = nullptr;
    if (!BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG)))
    {
        return false;
    }

    // Ohne eigenes Hash-Objekt-Puffer verwaltet BCrypt den Speicher selbst (ab Windows 7).
    bool ok = false;
    BCRYPT_HASH_HANDLE hash = nullptr;
    // BCrypt nimmt den Schluessel als PUCHAR, liest ihn aber nur.
    if (BCRYPT_SUCCESS(BCryptCreateHash(alg, &hash, nullptr, 0, const_cast<PUCHAR>(key), static_cast<ULONG>(keyLen), 0)))
    {
        ok = BCRYPT_SUCCESS(BCryptHashData(hash, const_cast<PUCHAR>(data), static_cast<ULONG>(dataLen), 0))
          && BCRYPT_SUCCESS(BCryptFinishHash(hash, out.data(), static_cast<ULONG>(out.size()), 0));
        BCryptDestroyHash(hash);
    }
    BCryptCloseAlgorithmProvider(alg, 0);
    return ok;
}

#else

bool OsRandom(u8* out, size_t len)
{
    FILE* f = std::fopen("/dev/urandom", "rb");
    if (!f)
    {
        return false;
    }
    const size_t got = std::fread(out, 1, len, f);
    std::fclose(f);
    return got == len;
}

bool HmacSha256(const u8* key, size_t keyLen, const u8* data, size_t dataLen, Mac& out)
{
    out = Portable::HmacSha256(key, keyLen, data, dataLen);
    return true;
}

#endif

std::string MakeSessionCode()
{
    u8 random[kSessionCodeLength];
    if (!OsRandom(random, sizeof(random)))
    {
        return {};
    }
    std::string code;
    for (const u8 r : random)
    {
        code += kSessionCodeAlphabet[r & 31]; // 256 ist ein Vielfaches von 32: keine Schieflage
    }
    return code;
}

std::string NormalizeSessionCode(const std::string& code)
{
    std::string out;
    for (const char ch : code)
    {
        if (ch == '-' || std::isspace(static_cast<unsigned char>(ch)))
        {
            continue;
        }
        out += static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    }
    return out;
}

bool IsValidSessionCode(const std::string& code)
{
    // find_first_not_of statt strchr: ein eingebettetes NUL gilt nicht.
    return code.size() == kSessionCodeLength && code.find_first_not_of(kSessionCodeAlphabet) == std::string::npos;
}

bool ConstantTimeEqual(const u8* a, const u8* b, size_t len)
{
    volatile u8 diff = 0;
    for (size_t i = 0; i < len; ++i)
    {
        diff = static_cast<u8>(diff | (a[i] ^ b[i]));
    }
    return diff == 0;
}

} // namespace Netplay
