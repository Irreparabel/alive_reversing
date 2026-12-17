#pragma once

#include <array>
#include <cstddef>
#include <cstring>

#include "../../Types.hpp"

// COOP: SHA-256 (FIPS 180-4) und HMAC (RFC 2104) ohne Fremdbibliothek.
// Nur fuer Nicht-Windows-Builds (CI-Matrix: Linux); auf Windows rechnet
// SessionAuth.cpp mit BCrypt. netplay_net_test prueft diese Umsetzung auf
// jeder Plattform gegen die Testvektoren aus RFC 4231 und gegen BCrypt.
namespace Netplay {
namespace Portable {

class Sha256 final
{
public:
    void Update(const u8* data, size_t len)
    {
        for (size_t i = 0; i < len; ++i)
        {
            mBlock[mBlockLen++] = data[i];
            if (mBlockLen == 64)
            {
                Compress();
                mBlockLen = 0;
            }
        }
        mTotalLen += len;
    }

    std::array<u8, 32> Finish()
    {
        const u64 bitLen = mTotalLen * 8;
        const u8 pad80 = 0x80;
        Update(&pad80, 1);
        const u8 zero = 0;
        while (mBlockLen != 56)
        {
            Update(&zero, 1);
        }
        u8 lenBytes[8];
        for (int i = 0; i < 8; ++i)
        {
            lenBytes[i] = static_cast<u8>(bitLen >> (56 - 8 * i));
        }
        Update(lenBytes, 8);

        std::array<u8, 32> out{};
        for (int i = 0; i < 8; ++i)
        {
            out[4 * i + 0] = static_cast<u8>(mState[i] >> 24);
            out[4 * i + 1] = static_cast<u8>(mState[i] >> 16);
            out[4 * i + 2] = static_cast<u8>(mState[i] >> 8);
            out[4 * i + 3] = static_cast<u8>(mState[i]);
        }
        return out;
    }

private:
    static u32 Rotr(u32 x, int n)
    {
        return (x >> n) | (x << (32 - n));
    }

    void Compress()
    {
        static const u32 k[64] = {
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
            0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
            0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
            0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
            0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
            0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
            0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
            0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

        u32 w[64];
        for (int i = 0; i < 16; ++i)
        {
            w[i] = (static_cast<u32>(mBlock[4 * i]) << 24) | (static_cast<u32>(mBlock[4 * i + 1]) << 16) | (static_cast<u32>(mBlock[4 * i + 2]) << 8) | static_cast<u32>(mBlock[4 * i + 3]);
        }
        for (int i = 16; i < 64; ++i)
        {
            const u32 s0 = Rotr(w[i - 15], 7) ^ Rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const u32 s1 = Rotr(w[i - 2], 17) ^ Rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }

        u32 a = mState[0], b = mState[1], c = mState[2], d = mState[3];
        u32 e = mState[4], f = mState[5], g = mState[6], h = mState[7];
        for (int i = 0; i < 64; ++i)
        {
            const u32 s1 = Rotr(e, 6) ^ Rotr(e, 11) ^ Rotr(e, 25);
            const u32 ch = (e & f) ^ (~e & g);
            const u32 t1 = h + s1 + ch + k[i] + w[i];
            const u32 s0 = Rotr(a, 2) ^ Rotr(a, 13) ^ Rotr(a, 22);
            const u32 maj = (a & b) ^ (a & c) ^ (b & c);
            const u32 t2 = s0 + maj;
            h = g;
            g = f;
            f = e;
            e = d + t1;
            d = c;
            c = b;
            b = a;
            a = t1 + t2;
        }
        mState[0] += a;
        mState[1] += b;
        mState[2] += c;
        mState[3] += d;
        mState[4] += e;
        mState[5] += f;
        mState[6] += g;
        mState[7] += h;
    }

    u32 mState[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    u8 mBlock[64] = {};
    size_t mBlockLen = 0;
    u64 mTotalLen = 0;
};

inline std::array<u8, 32> HmacSha256(const u8* key, size_t keyLen, const u8* data, size_t dataLen)
{
    u8 block[64] = {};
    if (keyLen > 64)
    {
        Sha256 kh;
        kh.Update(key, keyLen);
        const std::array<u8, 32> digest = kh.Finish();
        std::memcpy(block, digest.data(), digest.size());
    }
    else if (keyLen > 0)
    {
        std::memcpy(block, key, keyLen);
    }

    u8 ipad[64];
    u8 opad[64];
    for (int i = 0; i < 64; ++i)
    {
        ipad[i] = static_cast<u8>(block[i] ^ 0x36);
        opad[i] = static_cast<u8>(block[i] ^ 0x5c);
    }

    Sha256 inner;
    inner.Update(ipad, sizeof(ipad));
    inner.Update(data, dataLen);
    const std::array<u8, 32> innerDigest = inner.Finish();

    Sha256 outer;
    outer.Update(opad, sizeof(opad));
    outer.Update(innerDigest.data(), innerDigest.size());
    return outer.Finish();
}

} // namespace Portable
} // namespace Netplay
