#pragma once

#include <array>
#include <cstddef>
#include <type_traits>
#include <variant>
#include <vector>

#include "../Types.hpp"

// COOP: Drahtprotokoll des Netzwerk-Coops. Header-only und engine-frei.
// Byte 0 ist der MsgType, die Felder folgen ohne Luecken in Little-Endian.
namespace Netplay {

constexpr u32 kMagic = 0x43454241; // "ABEC"
constexpr u16 kProtocolVersion = 5; // 5: Spielstand laden (SaveChunk, loadSave in StartSession)
// // 2: Sitzungscode (Challenge/Auth), Sitzungsnummer in Checksum/Desync; 3: freeRoam in StartSession;
                                    // 4: frei ist Standard, ein Host ohne Schalter schickt freeRoam=1 (-coop_leash: 0)

enum class MsgType : u8
{
    Hello = 1,
    Welcome,
    Reject,
    StartSession,
    Input,
    Checksum,
    Desync,
    Bye,
    Challenge, // Host -> Gast nach passendem Hello
    Auth,      // Gast -> Host: HMAC-SHA256(Sitzungscode, Nonce)
    SaveChunk  // Host -> Gast vor StartSession: ein Stueck des zu ladenden Spielstands
};

enum class RejectReason : u8
{
    BadMagic = 1,
    Protocol,
    Build,
    Data,
    Busy,
    Code,  // falscher Sitzungscode
    Locked // zu viele Fehlversuche, der Host nimmt in diesem Lauf niemanden mehr an
};

struct Hello
{
    u32 magic;
    u16 protocolVersion;
    u64 buildId;
    u64 dataHash;
};

struct Welcome
{
    u8 guestSlot;
};

struct Reject
{
    RejectReason reason;
};

struct StartSession
{
    u8 inputDelay;
    u16 checksumInterval;
    u32 frameCount;
    u8 rng[5]; // AE-Index, HintFly, Leaf, Slog, Well
    u8 startInMap;
    u16 level, path, camera;
    s16 xpos, ypos;
    u8 freeRoam; // 1 frei (Standard), 0 bei -coop_leash: der Host entscheidet fuer beide
    u8 loadSave; // 1: statt "Neues Spiel" den zuvor geschickten Spielstand laden
};

struct InputMsg
{
    u32 frame;
    u32 pad;
    u8 session; // setzt NetSession; trennt Nachzuegler einer frueheren Sitzung ab
};

struct ChecksumMsg
{
    u32 simFrame;
    u64 hash;
    u8 session; // setzt NetSession, wie bei InputMsg
};

struct DesyncMsg
{
    u32 simFrame;
    u8 session; // setzt NetSession, wie bei InputMsg
};

struct Bye
{
    u8 reason;
};

constexpr size_t kNonceSize = 32;
constexpr size_t kMacSize = 32;

struct Challenge
{
    std::array<u8, kNonceSize> nonce; // aus dem Betriebssystem-Zufall, je Verbindungsversuch neu
};

struct AuthMsg
{
    std::array<u8, kMacSize> mac; // HMAC-SHA256(Sitzungscode, nonce); der Code selbst geht nie ueber die Leitung
};

constexpr size_t kSaveChunkSize = 192; // passt mit Kopf in ein Paket (NetSession: 256 Bytes)

struct SaveChunk
{
    u16 index; // ab 0, lueckenlos
    std::array<u8, kSaveChunkSize> data;
};

// Reihenfolge wie MsgType.
using Message = std::variant<Hello, Welcome, Reject, StartSession, InputMsg, ChecksumMsg, DesyncMsg, Bye, Challenge, AuthMsg, SaveChunk>;

namespace Detail {

class Writer final
{
public:
    template <class T>
    void Put(T value)
    {
        const u64 bits = static_cast<u64>(static_cast<std::make_unsigned_t<T>>(value));
        for (size_t i = 0; i < sizeof(T); ++i)
        {
            mBytes.push_back(static_cast<u8>(bits >> (8 * i)));
        }
    }

    std::vector<u8> mBytes;
};

// Liest nie ueber das Ende hinaus; ein zu kurzer Puffer faellt erst bei Complete() auf.
class Reader final
{
public:
    Reader(const u8* data, size_t len)
        : mData(data)
        , mLen(len)
    {
    }

    template <class T>
    void Get(T& value)
    {
        if (mLen - mPos < sizeof(T))
        {
            mTruncated = true;
            mPos = mLen;
            value = T{};
            return;
        }

        u64 bits = 0;
        for (size_t i = 0; i < sizeof(T); ++i)
        {
            bits |= static_cast<u64>(mData[mPos++]) << (8 * i);
        }
        value = static_cast<T>(bits);
    }

    // Genau alle Bytes verbraucht, keins gefehlt und keins uebrig.
    bool Complete() const
    {
        return !mTruncated && mPos == mLen;
    }

private:
    const u8* mData;
    size_t mLen;
    size_t mPos = 0;
    bool mTruncated = false;
};

} // namespace Detail

inline std::vector<u8> Encode(const Message& m)
{
    Detail::Writer w;
    w.Put(static_cast<u8>(m.index() + 1));

    std::visit(
        [&w](const auto& msg)
        {
            using T = std::decay_t<decltype(msg)>;
            if constexpr (std::is_same_v<T, Hello>)
            {
                w.Put(msg.magic);
                w.Put(msg.protocolVersion);
                w.Put(msg.buildId);
                w.Put(msg.dataHash);
            }
            else if constexpr (std::is_same_v<T, Welcome>)
            {
                w.Put(msg.guestSlot);
            }
            else if constexpr (std::is_same_v<T, Reject>)
            {
                w.Put(static_cast<u8>(msg.reason));
            }
            else if constexpr (std::is_same_v<T, StartSession>)
            {
                w.Put(msg.inputDelay);
                w.Put(msg.checksumInterval);
                w.Put(msg.frameCount);
                for (const u8 value : msg.rng)
                {
                    w.Put(value);
                }
                w.Put(msg.startInMap);
                w.Put(msg.level);
                w.Put(msg.path);
                w.Put(msg.camera);
                w.Put(msg.xpos);
                w.Put(msg.ypos);
                w.Put(msg.freeRoam);
                w.Put(msg.loadSave);
            }
            else if constexpr (std::is_same_v<T, InputMsg>)
            {
                w.Put(msg.frame);
                w.Put(msg.pad);
                w.Put(msg.session);
            }
            else if constexpr (std::is_same_v<T, ChecksumMsg>)
            {
                w.Put(msg.simFrame);
                w.Put(msg.hash);
                w.Put(msg.session);
            }
            else if constexpr (std::is_same_v<T, DesyncMsg>)
            {
                w.Put(msg.simFrame);
                w.Put(msg.session);
            }
            else if constexpr (std::is_same_v<T, Challenge>)
            {
                for (const u8 value : msg.nonce)
                {
                    w.Put(value);
                }
            }
            else if constexpr (std::is_same_v<T, AuthMsg>)
            {
                for (const u8 value : msg.mac)
                {
                    w.Put(value);
                }
            }
            else if constexpr (std::is_same_v<T, SaveChunk>)
            {
                w.Put(msg.index);
                for (const u8 value : msg.data)
                {
                    w.Put(value);
                }
            }
            else
            {
                static_assert(std::is_same_v<T, Bye>, "Nachrichtentyp ohne Kodierung");
                w.Put(msg.reason);
            }
        },
        m);

    return w.mBytes;
}

// false bei unbekanntem Typ oder falscher Laenge; out bleibt dann unveraendert.
// Die Feldwerte selbst werden nicht geprueft.
inline bool Decode(const u8* data, size_t len, Message& out)
{
    Detail::Reader r(data, len);
    u8 type = 0;
    r.Get(type);

    Message result;
    switch (static_cast<MsgType>(type))
    {
        case MsgType::Hello:
        {
            Hello msg{};
            r.Get(msg.magic);
            r.Get(msg.protocolVersion);
            r.Get(msg.buildId);
            r.Get(msg.dataHash);
            result = msg;
            break;
        }
        case MsgType::Welcome:
        {
            Welcome msg{};
            r.Get(msg.guestSlot);
            result = msg;
            break;
        }
        case MsgType::Reject:
        {
            u8 reason = 0;
            r.Get(reason);
            result = Reject{static_cast<RejectReason>(reason)};
            break;
        }
        case MsgType::StartSession:
        {
            StartSession msg{};
            r.Get(msg.inputDelay);
            r.Get(msg.checksumInterval);
            r.Get(msg.frameCount);
            for (u8& value : msg.rng)
            {
                r.Get(value);
            }
            r.Get(msg.startInMap);
            r.Get(msg.level);
            r.Get(msg.path);
            r.Get(msg.camera);
            r.Get(msg.xpos);
            r.Get(msg.ypos);
            r.Get(msg.freeRoam);
            r.Get(msg.loadSave);
            result = msg;
            break;
        }
        case MsgType::Input:
        {
            InputMsg msg{};
            r.Get(msg.frame);
            r.Get(msg.pad);
            r.Get(msg.session);
            result = msg;
            break;
        }
        case MsgType::Checksum:
        {
            ChecksumMsg msg{};
            r.Get(msg.simFrame);
            r.Get(msg.hash);
            r.Get(msg.session);
            result = msg;
            break;
        }
        case MsgType::Desync:
        {
            DesyncMsg msg{};
            r.Get(msg.simFrame);
            r.Get(msg.session);
            result = msg;
            break;
        }
        case MsgType::Bye:
        {
            Bye msg{};
            r.Get(msg.reason);
            result = msg;
            break;
        }
        case MsgType::Challenge:
        {
            Challenge msg{};
            for (u8& value : msg.nonce)
            {
                r.Get(value);
            }
            result = msg;
            break;
        }
        case MsgType::Auth:
        {
            AuthMsg msg{};
            for (u8& value : msg.mac)
            {
                r.Get(value);
            }
            result = msg;
            break;
        }
        case MsgType::SaveChunk:
        {
            SaveChunk msg{};
            r.Get(msg.index);
            for (u8& value : msg.data)
            {
                r.Get(value);
            }
            result = msg;
            break;
        }
        default:
            return false;
    }

    if (!r.Complete())
    {
        return false;
    }

    out = result;
    return true;
}

} // namespace Netplay
