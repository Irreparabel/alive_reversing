#include <gmock/gmock.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "Netplay/Handshake.hpp"
#include "Netplay/Lockstep.hpp"
#include "Netplay/Net/NetSession.hpp"
#include "Netplay/Net/SessionAuth.hpp"
#include "Netplay/Net/Sha256Portable.hpp"
#include "Netplay/StateHash.hpp"

// Nach gtest: enet.h zieht auf Windows windows.h herein.
#include <enet/enet.h>

TEST(Enet, VerbindetZweiHostsUeberLoopback) {
    ASSERT_EQ(0, enet_initialize());
    ENetAddress a{}; ASSERT_EQ(0, enet_address_set_host(&a, "127.0.0.1")); a.port = 0;
    ENetHost* server = enet_host_create(&a, 1, 1, 0, 0);
    ASSERT_NE(nullptr, server);
    ENetAddress bound{}; ASSERT_EQ(0, enet_socket_get_address(server->socket, &bound));
    ENetHost* client = enet_host_create(nullptr, 1, 1, 0, 0);
    ASSERT_NE(nullptr, client);
    ENetAddress to{}; enet_address_set_host(&to, "127.0.0.1"); to.port = bound.port;
    ASSERT_NE(nullptr, enet_host_connect(client, &to, 1, 0));
    bool serverSaw = false, clientSaw = false;
    for (int i = 0; i < 200 && !(serverSaw && clientSaw); ++i) {
        ENetEvent e;
        while (enet_host_service(server, &e, 5) > 0) serverSaw |= e.type == ENET_EVENT_TYPE_CONNECT;
        while (enet_host_service(client, &e, 5) > 0) clientSaw |= e.type == ENET_EVENT_TYPE_CONNECT;
    }
    EXPECT_TRUE(serverSaw); EXPECT_TRUE(clientSaw);
    enet_host_destroy(client); enet_host_destroy(server); enet_deinitialize();
}

namespace {

using Clock = std::chrono::steady_clock;
using Netplay::NetSession;
using Netplay::NetState;

const char* const kLoopback = "127.0.0.1";
const char* const kOtherLoopback = "127.0.0.2"; // zweite Absenderadresse fuer fremde Peers

// Roher ENet-Host fuer feindliche oder nachgebaute Gegenstellen; bindAddr nullptr: beliebig.
ENetHost* RawHost(const char* bindAddr, size_t peers)
{
    ENetAddress a{};
    if (bindAddr)
    {
        enet_address_set_host_ip(&a, bindAddr);
        a.port = 0;
        return enet_host_create(&a, peers, 1, 0, 0);
    }
    return enet_host_create(nullptr, peers, 1, 0, 0);
}

// Bedient raw, bis pred() gilt oder timeoutMs vergeht; jedes Ereignis geht an onEvent.
bool ServiceUntil(ENetHost* raw, const std::function<void(const ENetEvent&)>& onEvent, const std::function<bool()>& pred, int timeoutMs)
{
    const auto deadline = Clock::now() + std::chrono::milliseconds(timeoutMs);
    while (!pred())
    {
        if (Clock::now() > deadline)
        {
            return false;
        }
        ENetEvent e;
        while (enet_host_service(raw, &e, 2) > 0)
        {
            onEvent(e);
            if (e.type == ENET_EVENT_TYPE_RECEIVE)
            {
                enet_packet_destroy(e.packet);
            }
        }
    }
    return true;
}

void SendBytes(ENetPeer* peer, const std::vector<u8>& bytes, enet_uint32 flags = ENET_PACKET_FLAG_RELIABLE)
{
    enet_peer_send(peer, 0, enet_packet_create(bytes.empty() ? nullptr : bytes.data(), bytes.size(), flags));
}

Netplay::Hello LocalHello()
{
    return {Netplay::kMagic, Netplay::kProtocolVersion, 0x1111222233334444ull, 0x5555666677778888ull};
}

// Wartet hoechstens timeoutMs, bis pred() gilt.
bool WaitFor(const std::function<bool()>& pred, int timeoutMs)
{
    const auto deadline = Clock::now() + std::chrono::milliseconds(timeoutMs);
    while (!pred())
    {
        if (Clock::now() > deadline)
        {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

bool IsConnected(const NetSession& s)
{
    return s.State() == NetState::Connected;
}

bool IsClosed(const NetSession& s)
{
    return s.State() == NetState::Closed;
}

struct Pair
{
    std::unique_ptr<NetSession> host;
    std::unique_ptr<NetSession> guest;
};

Pair Connect()
{
    Pair p;
    p.host = NetSession::Host(0, LocalHello(), kLoopback);
    p.guest = NetSession::Join(kLoopback, p.host->BoundPort(), LocalHello(), p.host->SessionCode());
    WaitFor([&] { return IsConnected(*p.host) && IsConnected(*p.guest); }, 2000);
    return p;
}

// Wartet auf die naechste Nachricht vom Typ T und verwirft andere.
template <class T>
std::optional<T> WaitForMsg(NetSession& s, int timeoutMs)
{
    std::optional<T> result;
    WaitFor(
        [&]
        {
            Netplay::Message m;
            while (s.Poll(m))
            {
                if (std::holds_alternative<T>(m))
                {
                    result = std::get<T>(m);
                    return true;
                }
            }
            return false;
        },
        timeoutMs);
    return result;
}

} // namespace

TEST(NetSession, HandshakeGelingt) {
    auto host = NetSession::Host(0, LocalHello(), kLoopback);
    ASSERT_NE(nullptr, host);
    ASSERT_NE(0, host->BoundPort());
    EXPECT_EQ(NetState::Connecting, host->State());
    auto guest = NetSession::Join(kLoopback, host->BoundPort(), LocalHello(), host->SessionCode());
    ASSERT_NE(nullptr, guest);
    EXPECT_TRUE(WaitFor([&] { return IsConnected(*host) && IsConnected(*guest); }, 2000))
        << host->CloseReason() << " / " << guest->CloseReason();
    // Fuer die Lobby "[Verbunden mit <ip>]".
    EXPECT_EQ("127.0.0.1", host->PeerAddress());
    EXPECT_EQ("127.0.0.1", guest->PeerAddress());
}

TEST(NetSession, AndereExeWirdMitKlartextAbgelehnt) {
    auto host = NetSession::Host(0, LocalHello(), kLoopback);
    auto other = LocalHello();
    other.buildId ^= 1;
    auto guest = NetSession::Join(kLoopback, host->BoundPort(), other, host->SessionCode());
    ASSERT_TRUE(WaitFor([&] { return IsClosed(*guest); }, 2000));
    EXPECT_EQ(Netplay::RejectText(Netplay::RejectReason::Build), guest->CloseReason());
    EXPECT_EQ(NetState::Connecting, host->State()); // Der Host wartet weiter auf einen passenden Gast.
}

TEST(NetSession, ZweiterGastIstBusy) {
    Pair p = Connect();
    ASSERT_TRUE(IsConnected(*p.host));
    ASSERT_TRUE(IsConnected(*p.guest));
    auto second = NetSession::Join(kLoopback, p.host->BoundPort(), LocalHello(), p.host->SessionCode());
    ASSERT_TRUE(WaitFor([&] { return IsClosed(*second); }, 2000));
    EXPECT_EQ(Netplay::RejectText(Netplay::RejectReason::Busy), second->CloseReason());
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    EXPECT_TRUE(IsConnected(*p.host));
    EXPECT_TRUE(IsConnected(*p.guest));
}

TEST(NetSession, HostNichtErreichbar) {
    u16 port = 0;
    {
        auto probe = NetSession::Host(0, LocalHello(), kLoopback);
        port = probe->BoundPort();
    }
    const auto start = Clock::now();
    auto guest = NetSession::Join(kLoopback, port, LocalHello(), "ABCDEFGH", 1000);
    ASSERT_TRUE(WaitFor([&] { return IsClosed(*guest); }, 2000));
    EXPECT_LT(Clock::now() - start, std::chrono::milliseconds(2000));
    EXPECT_EQ("Keine Verbindung zu 127.0.0.1:" + std::to_string(port) + ".", guest->CloseReason());
}

TEST(NetSession, PortBelegt) {
    auto first = NetSession::Host(0, LocalHello(), kLoopback);
    const u16 port = first->BoundPort();
    auto second = NetSession::Host(port, LocalHello(), kLoopback);
    ASSERT_NE(nullptr, second);
    EXPECT_EQ(NetState::Closed, second->State());
    EXPECT_EQ("Port " + std::to_string(port) + " ist belegt.", second->CloseReason());
    EXPECT_EQ(NetState::Connecting, first->State());
}

TEST(NetSession, LangesNichtPollenTrenntNicht) {
    Pair p = Connect();
    ASSERT_TRUE(IsConnected(*p.host));
    ASSERT_TRUE(IsConnected(*p.guest));
    // Der Host sendet und pollt weiter, der Gast tut 20 s lang nichts.
    const auto end = Clock::now() + std::chrono::seconds(20);
    u32 frame = 0;
    while (Clock::now() < end)
    {
        p.host->Send(Netplay::ChecksumMsg{frame++, 1});
        Netplay::Message m;
        while (p.host->Poll(m)) {}
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    EXPECT_TRUE(IsConnected(*p.host)) << p.host->CloseReason();
    EXPECT_TRUE(IsConnected(*p.guest)) << p.guest->CloseReason();
    // Alles kommt in Reihenfolge an.
    u32 expected = 0;
    Netplay::Message m;
    while (p.guest->Poll(m))
    {
        ASSERT_TRUE(std::holds_alternative<Netplay::ChecksumMsg>(m));
        EXPECT_EQ(expected++, std::get<Netplay::ChecksumMsg>(m).simFrame);
    }
    EXPECT_EQ(frame, expected);
}

TEST(NetSession, VerschwundenerPartnerWirdErkannt) {
    Pair p = Connect();
    ASSERT_TRUE(IsConnected(*p.host));
    const auto start = Clock::now();
    p.guest.reset(); // ohne Close: kein Bye, keine Trennmeldung
    ASSERT_TRUE(WaitFor([&] { return IsClosed(*p.host); }, 12000));
    EXPECT_LT(Clock::now() - start, std::chrono::seconds(12));
    EXPECT_EQ("Verbindung zum Mitspieler verloren.", p.host->CloseReason());
}

TEST(NetSession, CloseMeldetSitzungsende) {
    Pair p = Connect();
    ASSERT_TRUE(IsConnected(*p.guest));
    p.host->Send(Netplay::ChecksumMsg{7, 7});
    p.host->Close(3);
    EXPECT_TRUE(IsClosed(*p.host));
    p.host.reset(); // Der Destruktor stellt Nachricht und Bye noch zu.
    ASSERT_TRUE(WaitFor([&] { return IsClosed(*p.guest); }, 2000));
    EXPECT_EQ("Mitspieler hat die Sitzung beendet.", p.guest->CloseReason());
    Netplay::Message m;
    ASSERT_TRUE(p.guest->Poll(m));
    EXPECT_EQ(7u, std::get<Netplay::ChecksumMsg>(m).simFrame);
    ASSERT_TRUE(p.guest->Poll(m));
    EXPECT_EQ(3, std::get<Netplay::Bye>(m).reason);
}

TEST(NetSession, UngueltigeStartSessionTrenntVerbindung) {
    Pair p = Connect();
    ASSERT_TRUE(IsConnected(*p.guest));
    Netplay::StartSession s{};
    s.inputDelay = 0; // erlaubt sind 1..10
    s.checksumInterval = 30;
    p.host->Send(s);
    ASSERT_TRUE(WaitFor([&] { return IsClosed(*p.guest); }, 2000));
    EXPECT_EQ("Ung\xc3\xbcltige Daten vom Mitspieler.", p.guest->CloseReason());
    Netplay::Message m;
    EXPECT_FALSE(p.guest->Poll(m)); // Die ungueltige Nachricht wird nicht ausgeliefert.
}

TEST(NetSession, StartSessionOhneChecksummenabstandWirdAbgelehnt) {
    Pair p = Connect();
    ASSERT_TRUE(IsConnected(*p.guest));
    Netplay::StartSession s{};
    s.inputDelay = 3;
    s.checksumInterval = 0;
    p.host->Send(s);
    ASSERT_TRUE(WaitFor([&] { return IsClosed(*p.guest); }, 2000));
    EXPECT_EQ("Ung\xc3\xbcltige Daten vom Mitspieler.", p.guest->CloseReason());
}

TEST(NetSession, SpielstandTeilKommtBeimGastAn) {
    Pair p = Connect();
    ASSERT_TRUE(IsConnected(*p.guest));
    Netplay::SaveChunk c{};
    c.index = 3;
    c.data[0] = 42;
    p.host->Send(c);
    const auto got = WaitForMsg<Netplay::SaveChunk>(*p.guest, 2000);
    ASSERT_TRUE(got.has_value());
    EXPECT_EQ(3, got->index);
    EXPECT_EQ(42, got->data[0]);
}

TEST(NetSession, SpielstandVomGastTrenntVerbindung) {
    Pair p = Connect();
    ASSERT_TRUE(IsConnected(*p.guest));
    p.guest->Send(Netplay::SaveChunk{});
    ASSERT_TRUE(WaitFor([&] { return IsClosed(*p.host); }, 2000));
}

TEST(NetSession, AltesInputNachStartSessionWirdVerworfen) {
    Pair p = Connect();
    ASSERT_TRUE(IsConnected(*p.guest));
    Netplay::StartSession s{};
    s.inputDelay = 3;
    s.checksumInterval = 30;
    p.host->Send(s); // Host beginnt Sitzung 1.
    // Der Gast hat die StartSession noch nicht abgeholt: sein Input gehoert zur alten Sitzung.
    p.guest->Send(Netplay::InputMsg{5, 0xAAAA, 0});
    ASSERT_TRUE(WaitForMsg<Netplay::StartSession>(*p.guest, 2000).has_value());
    p.guest->Send(Netplay::InputMsg{6, 0xBBBB, 0}); // Die Sitzungsnummer setzt NetSession.
    const auto in = WaitForMsg<Netplay::InputMsg>(*p.host, 2000);
    ASSERT_TRUE(in.has_value());
    EXPECT_EQ(6u, in->frame);
    EXPECT_EQ(0xBBBBu, in->pad);
}

TEST(NetSession, FremdeVerbindungenBlockierenDenGastNicht) {
    auto host = NetSession::Host(0, LocalHello(), kLoopback);
    ASSERT_EQ(0, enet_initialize());
    ENetHost* raw = RawHost(kOtherLoopback, 2);
    ASSERT_NE(nullptr, raw);
    ENetAddress to{};
    enet_address_set_host(&to, kLoopback);
    to.port = host->BoundPort();
    ENetPeer* idle = enet_host_connect(raw, &to, 1, 0);    // verbindet und schweigt
    ENetPeer* garbage = enet_host_connect(raw, &to, 1, 0); // schickt Muell statt Hello
    ASSERT_NE(nullptr, idle);
    ASSERT_NE(nullptr, garbage);
    int connected = 0;
    for (int i = 0; i < 200 && connected < 2; ++i)
    {
        ENetEvent e;
        while (enet_host_service(raw, &e, 5) > 0)
        {
            connected += e.type == ENET_EVENT_TYPE_CONNECT;
        }
    }
    ASSERT_EQ(2, connected);
    const u8 junk[] = {0x04, 0xFF}; // StartSession, abgeschnitten
    enet_peer_send(garbage, 0, enet_packet_create(junk, sizeof(junk), ENET_PACKET_FLAG_RELIABLE));
    std::vector<u8> big(4096, 0x01); // ueber maximumPacketSize
    enet_peer_send(garbage, 0, enet_packet_create(big.data(), big.size(), ENET_PACKET_FLAG_RELIABLE));
    for (int i = 0; i < 20; ++i)
    {
        ENetEvent e;
        while (enet_host_service(raw, &e, 5) > 0) {}
    }

    auto guest = NetSession::Join(kLoopback, host->BoundPort(), LocalHello(), host->SessionCode());
    EXPECT_TRUE(WaitFor([&] { return IsConnected(*host) && IsConnected(*guest); }, 2000))
        << host->CloseReason() << " / " << guest->CloseReason();

    enet_host_destroy(raw);
    enet_deinitialize();
}

// ---- Sitzungscode und Haertung (Task 6b) ----

namespace {

std::vector<u8> Bytes(const std::string& s)
{
    return std::vector<u8>(s.begin(), s.end());
}

std::string Hex(const Netplay::Mac& m)
{
    static const char* const kDigits = "0123456789abcdef";
    std::string out;
    for (const u8 b : m)
    {
        out += kDigits[b >> 4];
        out += kDigits[b & 15];
    }
    return out;
}

struct HmacCase
{
    std::vector<u8> key;
    std::vector<u8> data;
    const char* expected;
};

// RFC 4231, Testfaelle 1, 2, 3 und 6 (Schluessel laenger als ein Block).
std::vector<HmacCase> Rfc4231()
{
    return {
        {std::vector<u8>(20, 0x0b), Bytes("Hi There"), "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7"},
        {Bytes("Jefe"), Bytes("what do ya want for nothing?"), "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843"},
        {std::vector<u8>(20, 0xaa), std::vector<u8>(50, 0xdd), "773ea91e36800e46854db8ebd09181a72959098b3ef8c122d9635514ced565fe"},
        {std::vector<u8>(131, 0xaa), Bytes("Test Using Larger Than Block-Size Key - Hash Key First"), "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54"},
    };
}

} // namespace

TEST(SessionAuth, HmacSha256NachRfc4231) {
    for (const auto& c : Rfc4231())
    {
        Netplay::Mac mac{};
        ASSERT_TRUE(Netplay::HmacSha256(c.key.data(), c.key.size(), c.data.data(), c.data.size(), mac));
        EXPECT_EQ(c.expected, Hex(mac));
    }
}

// Die Ersatzumsetzung fuer Nicht-Windows wird hier mitgeprueft, auch wenn sie auf Windows nicht verwendet wird.
TEST(SessionAuth, PortablesHmacSha256NachRfc4231) {
    for (const auto& c : Rfc4231())
    {
        const Netplay::Mac mac = Netplay::Portable::HmacSha256(c.key.data(), c.key.size(), c.data.data(), c.data.size());
        EXPECT_EQ(c.expected, Hex(mac));
    }
}

TEST(SessionAuth, PortablesHmacGleichtDerPlattform) {
    std::vector<u8> key(8, 0);
    std::vector<u8> data;
    for (size_t len : {size_t{0}, size_t{1}, size_t{55}, size_t{56}, size_t{63}, size_t{64}, size_t{65}, size_t{200}})
    {
        data.resize(len);
        ASSERT_TRUE(Netplay::OsRandom(key.data(), key.size()));
        if (len > 0)
        {
            ASSERT_TRUE(Netplay::OsRandom(data.data(), data.size()));
        }
        Netplay::Mac platform{};
        ASSERT_TRUE(Netplay::HmacSha256(key.data(), key.size(), data.data(), data.size(), platform));
        EXPECT_EQ(Hex(platform), Hex(Netplay::Portable::HmacSha256(key.data(), key.size(), data.data(), data.size()))) << len;
    }
}

TEST(SessionAuth, KonstantzeitVergleich) {
    Netplay::Mac a{};
    Netplay::Mac b{};
    EXPECT_TRUE(Netplay::ConstantTimeEqual(a.data(), b.data(), a.size()));
    for (size_t i : {size_t{0}, size_t{17}, size_t{31}})
    {
        b = a;
        b[i] ^= 0x80;
        EXPECT_FALSE(Netplay::ConstantTimeEqual(a.data(), b.data(), a.size())) << i;
    }
}

TEST(SessionAuth, SitzungscodeAusUnverwechselbarenZeichen) {
    const std::string alphabet = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";
    std::string seen;
    for (int i = 0; i < 50; ++i)
    {
        const std::string code = Netplay::MakeSessionCode();
        ASSERT_EQ(8u, code.size());
        for (const char ch : code)
        {
            EXPECT_NE(std::string::npos, alphabet.find(ch)) << code;
        }
        seen += code;
    }
    EXPECT_EQ(std::string::npos, seen.find_first_of("01OI"));
    EXPECT_NE(Netplay::MakeSessionCode(), Netplay::MakeSessionCode());
}

TEST(SessionAuth, EingabeWirdNormalisiert) {
    EXPECT_EQ("ABCD2345", Netplay::NormalizeSessionCode(" abcd-2345 "));
    EXPECT_EQ("ABCD2345", Netplay::NormalizeSessionCode("ABCD2345"));
    // Aus einer Nachricht kopiert: Zeilenumbrueche und sonstiger Leerraum.
    EXPECT_EQ("ABCD2345", Netplay::NormalizeSessionCode("\r\nab cd\n23\v45\f\r\n"));
}

TEST(NetSession, HostHatSitzungscode) {
    auto host = NetSession::Host(0, LocalHello(), kLoopback);
    EXPECT_EQ(8u, host->SessionCode().size());
    auto other = NetSession::Host(0, LocalHello(), kLoopback);
    EXPECT_NE(host->SessionCode(), other->SessionCode());
}

TEST(NetSession, CodeKleinUndMitBindestrichGilt) {
    auto host = NetSession::Host(0, LocalHello(), kLoopback);
    std::string code = host->SessionCode();
    for (char& ch : code)
    {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    code.insert(4, "-");
    auto guest = NetSession::Join(kLoopback, host->BoundPort(), LocalHello(), code);
    EXPECT_TRUE(WaitFor([&] { return IsConnected(*host) && IsConnected(*guest); }, 2000))
        << host->CloseReason() << " / " << guest->CloseReason();
}

TEST(NetSession, FalscherCodeWirdAbgelehnt) {
    auto host = NetSession::Host(0, LocalHello(), kLoopback);
    std::string wrong = host->SessionCode();
    wrong[0] = wrong[0] == 'A' ? 'B' : 'A';
    auto guest = NetSession::Join(kLoopback, host->BoundPort(), LocalHello(), wrong);
    ASSERT_TRUE(WaitFor([&] { return IsClosed(*guest); }, 2000));
    EXPECT_EQ("Falscher Sitzungscode.", guest->CloseReason());
    EXPECT_EQ(NetState::Connecting, host->State()); // ein Fehlversuch sperrt noch nicht

    auto right = NetSession::Join(kLoopback, host->BoundPort(), LocalHello(), host->SessionCode());
    EXPECT_TRUE(WaitFor([&] { return IsConnected(*host) && IsConnected(*right); }, 2000))
        << host->CloseReason() << " / " << right->CloseReason();
}

TEST(NetSession, NachFuenfFehlversuchenNimmtDerHostKeineMehrAn) {
    auto host = NetSession::Host(0, LocalHello(), kLoopback);
    for (int i = 0; i < 5; ++i)
    {
        auto guest = NetSession::Join(kLoopback, host->BoundPort(), LocalHello(), "WRNG2345");
        ASSERT_TRUE(WaitFor([&] { return IsClosed(*guest); }, 2000)) << i;
        EXPECT_EQ(i < 4 ? "Falscher Sitzungscode." : Netplay::RejectText(Netplay::RejectReason::Locked), guest->CloseReason()) << i;
    }
    ASSERT_TRUE(WaitFor([&] { return IsClosed(*host); }, 2000));
    EXPECT_EQ("Zu viele falsche Sitzungscodes \xe2\x80\x93 der Host nimmt in diesem Lauf keine Mitspieler mehr an.", host->CloseReason());

    auto right = NetSession::Join(kLoopback, host->BoundPort(), LocalHello(), host->SessionCode(), 1000);
    ASSERT_TRUE(WaitFor([&] { return IsClosed(*right); }, 3000));
    EXPECT_NE(NetState::Connected, right->State());
}

// Eine nachgebaute Gegenstelle zeichnet alles auf, was der Gast schickt: der Code
// steht in keinem Paket, und die Antwort ist HMAC-SHA256(Code, Nonce).
TEST(NetSession, CodeGehtNichtImKlartextUeberDieLeitung) {
    ASSERT_EQ(0, enet_initialize());
    ENetHost* fake = RawHost(kLoopback, 1);
    ASSERT_NE(nullptr, fake);
    ENetAddress bound{};
    ASSERT_EQ(0, enet_socket_get_address(fake->socket, &bound));

    const std::string code = "QWER5678";
    auto guest = NetSession::Join(kLoopback, bound.port, LocalHello(), code);

    Netplay::Challenge challenge{};
    for (size_t i = 0; i < challenge.nonce.size(); ++i)
    {
        challenge.nonce[i] = static_cast<u8>(0xC0 + i);
    }
    std::vector<std::vector<u8>> received;
    std::optional<Netplay::AuthMsg> auth;
    ServiceUntil(
        fake,
        [&](const ENetEvent& e)
        {
            if (e.type != ENET_EVENT_TYPE_RECEIVE)
            {
                return;
            }
            received.emplace_back(e.packet->data, e.packet->data + e.packet->dataLength);
            Netplay::Message m;
            if (!Netplay::Decode(e.packet->data, e.packet->dataLength, m))
            {
                return;
            }
            if (std::holds_alternative<Netplay::Hello>(m))
            {
                SendBytes(e.peer, Netplay::Encode(challenge));
            }
            else if (const auto* a = std::get_if<Netplay::AuthMsg>(&m))
            {
                auth = *a;
            }
        },
        [&] { return auth.has_value(); },
        2000);

    ASSERT_TRUE(auth.has_value());
    Netplay::Mac expected{};
    ASSERT_TRUE(Netplay::HmacSha256(reinterpret_cast<const u8*>(code.data()), code.size(), challenge.nonce.data(), challenge.nonce.size(), expected));
    EXPECT_EQ(Hex(expected), Hex(auth->mac));
    for (const auto& packet : received)
    {
        EXPECT_EQ(packet.end(), std::search(packet.begin(), packet.end(), code.begin(), code.end()));
    }
    EXPECT_EQ(NetState::Connecting, guest->State()); // ohne Welcome kein Connected

    guest.reset();
    enet_host_destroy(fake);
    enet_deinitialize();
}

namespace {

const char* const kInvalidData = "Ung\xc3\xbcltige Daten vom Mitspieler.";

// Nachgebauter Host: beantwortet das Hello des Gastes mit replies und wartet, bis
// der Gast Closed ist. Zaehlt die Auth-Antworten des Gastes.
void FakeHostAnswersHello(const std::vector<Netplay::Message>& replies, int expectedAuths)
{
    ASSERT_EQ(0, enet_initialize());
    ENetHost* fake = RawHost(kLoopback, 1);
    ASSERT_NE(nullptr, fake);
    ENetAddress bound{};
    ASSERT_EQ(0, enet_socket_get_address(fake->socket, &bound));
    auto guest = NetSession::Join(kLoopback, bound.port, LocalHello(), "QWER5678");

    int auths = 0;
    bool connected = false;
    ServiceUntil(
        fake,
        [&](const ENetEvent& e)
        {
            Netplay::Message m;
            if (e.type != ENET_EVENT_TYPE_RECEIVE || !Netplay::Decode(e.packet->data, e.packet->dataLength, m))
            {
                return;
            }
            auths += std::holds_alternative<Netplay::AuthMsg>(m);
            if (std::holds_alternative<Netplay::Hello>(m))
            {
                for (const Netplay::Message& reply : replies)
                {
                    SendBytes(e.peer, Netplay::Encode(reply));
                }
            }
        },
        [&]
        {
            connected |= IsConnected(*guest);
            return IsClosed(*guest);
        },
        2000);
    // Noch unterwegs befindliche Antworten des Gastes einsammeln.
    ServiceUntil(
        fake,
        [&](const ENetEvent& e)
        {
            Netplay::Message m;
            if (e.type == ENET_EVENT_TYPE_RECEIVE && Netplay::Decode(e.packet->data, e.packet->dataLength, m))
            {
                auths += std::holds_alternative<Netplay::AuthMsg>(m);
            }
        },
        [] { return false; }, 100);

    EXPECT_FALSE(connected);
    EXPECT_TRUE(IsClosed(*guest));
    EXPECT_EQ(kInvalidData, guest->CloseReason());
    EXPECT_LE(auths, expectedAuths);

    guest.reset();
    enet_host_destroy(fake);
    enet_deinitialize();
}

// Nachgebauter Gast: schickt first; kommt eine Challenge, folgt afterChallenge.
// Der Host muss sofort trennen (nicht erst nach der Handshake-Frist) und darf nichts ablehnen.
void ExpectHostDrops(NetSession& host, const Netplay::Message& first, const std::optional<Netplay::Message>& afterChallenge)
{
    ASSERT_EQ(0, enet_initialize());
    ENetHost* raw = RawHost(kOtherLoopback, 1);
    ASSERT_NE(nullptr, raw);
    ENetAddress to{};
    enet_address_set_host_ip(&to, kLoopback);
    to.port = host.BoundPort();
    ASSERT_NE(nullptr, enet_host_connect(raw, &to, 1, 0));

    int challenges = 0;
    int others = 0;
    bool dropped = false;
    ServiceUntil(
        raw,
        [&](const ENetEvent& e)
        {
            if (e.type == ENET_EVENT_TYPE_CONNECT)
            {
                SendBytes(e.peer, Netplay::Encode(first));
            }
            else if (e.type == ENET_EVENT_TYPE_DISCONNECT)
            {
                dropped = true;
            }
            else if (e.type == ENET_EVENT_TYPE_RECEIVE)
            {
                Netplay::Message m;
                if (Netplay::Decode(e.packet->data, e.packet->dataLength, m) && std::holds_alternative<Netplay::Challenge>(m))
                {
                    if (++challenges == 1 && afterChallenge)
                    {
                        SendBytes(e.peer, Netplay::Encode(*afterChallenge));
                    }
                }
                else
                {
                    ++others;
                }
            }
        },
        [&] { return dropped; },
        1500);

    EXPECT_TRUE(dropped);
    EXPECT_EQ(afterChallenge ? 1 : 0, challenges);
    EXPECT_EQ(0, others);
    EXPECT_EQ(NetState::Connecting, host.State());
    enet_host_destroy(raw);
    enet_deinitialize();
}

// Kein Fehlversuch gezaehlt: vier falsche Codes sperren noch nicht, der richtige kommt durch.
void ExpectNoFailureCounted(NetSession& host)
{
    for (int i = 0; i < 4; ++i)
    {
        auto wrong = NetSession::Join(kLoopback, host.BoundPort(), LocalHello(), "WRNG2345");
        ASSERT_TRUE(WaitFor([&] { return IsClosed(*wrong); }, 2000)) << i;
        ASSERT_EQ("Falscher Sitzungscode.", wrong->CloseReason()) << i;
    }
    auto right = NetSession::Join(kLoopback, host.BoundPort(), LocalHello(), host.SessionCode());
    EXPECT_TRUE(WaitFor([&] { return IsConnected(host) && IsConnected(*right); }, 2000))
        << host.CloseReason() << " / " << right->CloseReason();
}

// Ein Code mit falschem Format scheitert sofort und erreicht den Host nie.
void ExpectRejectedLocally(const std::string& code, const std::string& reason)
{
    ASSERT_EQ(0, enet_initialize());
    ENetHost* fake = RawHost(kLoopback, 1);
    ASSERT_NE(nullptr, fake);
    ENetAddress bound{};
    ASSERT_EQ(0, enet_socket_get_address(fake->socket, &bound));

    auto guest = NetSession::Join(kLoopback, bound.port, LocalHello(), code);
    EXPECT_EQ(NetState::Closed, guest->State()) << code;
    EXPECT_EQ(reason, guest->CloseReason()) << code;

    int events = 0;
    ServiceUntil(fake, [&](const ENetEvent&) { ++events; }, [] { return false; }, 100);
    EXPECT_EQ(0, events) << code;

    guest.reset();
    enet_host_destroy(fake);
    enet_deinitialize();
}

} // namespace

TEST(NetSession, GastWelcomeOhneChallengeIstVerstoss) {
    FakeHostAnswersHello({Netplay::Welcome{1}}, 0);
}

TEST(NetSession, GastZweiteChallengeIstVerstoss) {
    FakeHostAnswersHello({Netplay::Challenge{}, Netplay::Challenge{}}, 1);
}

TEST(NetSession, HostTrenntBeiAuthVorHelloOhneFehlversuch) {
    auto host = NetSession::Host(0, LocalHello(), kLoopback);
    ExpectHostDrops(*host, Netplay::AuthMsg{}, std::nullopt);
    ExpectNoFailureCounted(*host);
}

TEST(NetSession, HostTrenntBeiDoppeltemHelloOhneFehlversuch) {
    auto host = NetSession::Host(0, LocalHello(), kLoopback);
    ExpectHostDrops(*host, LocalHello(), Netplay::Message{LocalHello()});
    ExpectNoFailureCounted(*host);
}

TEST(NetSession, LeererCodeScheitertOhneVerbindung) {
    const std::string reason = "Kein Sitzungscode angegeben: Bitte den Code des Hosts mit -code=XXXXXXXX angeben.";
    ExpectRejectedLocally("", reason);
    ExpectRejectedLocally(" - \r\n", reason);
}

TEST(NetSession, CodeMitFalschemFormatScheitertOhneVerbindung) {
    const std::string reason = "Ung\xc3\xbcltiger Sitzungscode: Er besteht aus 8 Zeichen, ohne 0, O, 1 und I.";
    ExpectRejectedLocally("ABCD234", reason);   // zu kurz
    ExpectRejectedLocally("ABCD23456", reason); // zu lang
    ExpectRejectedLocally("ABCD234O", reason);  // Zeichen ausserhalb des Alphabets
    ExpectRejectedLocally("ABCD_2345", reason);
    ExpectRejectedLocally(std::string("ABCD234\0", 8), reason);
}

TEST(NetSession, AltePruefsummeUndDesyncNachStartSessionWerdenVerworfen) {
    Pair p = Connect();
    ASSERT_TRUE(IsConnected(*p.guest));
    Netplay::StartSession s{};
    s.inputDelay = 3;
    s.checksumInterval = 30;
    p.host->Send(s); // Host beginnt Sitzung 1.
    // Der Gast hat die StartSession noch nicht abgeholt: beides gehoert zur alten Sitzung.
    p.guest->Send(Netplay::ChecksumMsg{30, 0xDEAD, 0});
    p.guest->Send(Netplay::DesyncMsg{30, 0});
    ASSERT_TRUE(WaitForMsg<Netplay::StartSession>(*p.guest, 2000).has_value());
    p.guest->Send(Netplay::ChecksumMsg{30, 0xBEEF, 0}); // Die Sitzungsnummer setzt NetSession.

    std::vector<Netplay::Message> got;
    WaitFor(
        [&]
        {
            Netplay::Message m;
            while (p.host->Poll(m))
            {
                got.push_back(m);
            }
            return !got.empty();
        },
        2000);
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    Netplay::Message m;
    while (p.host->Poll(m))
    {
        got.push_back(m);
    }
    ASSERT_EQ(1u, got.size());
    ASSERT_TRUE(std::holds_alternative<Netplay::ChecksumMsg>(got[0]));
    EXPECT_EQ(0xBEEFu, std::get<Netplay::ChecksumMsg>(got[0]).hash);
    EXPECT_TRUE(IsConnected(*p.host));
}

// Ein Peer ohne Handshake fliegt nach kurzer Frist, nicht erst nach 5 s.
TEST(NetSession, SchweigenderPeerFliegtNachKurzerFrist) {
    auto host = NetSession::Host(0, LocalHello(), kLoopback);
    ASSERT_EQ(0, enet_initialize());
    ENetHost* raw = RawHost(kOtherLoopback, 1);
    ASSERT_NE(nullptr, raw);
    ENetAddress to{};
    enet_address_set_host_ip(&to, kLoopback);
    to.port = host->BoundPort();
    ASSERT_NE(nullptr, enet_host_connect(raw, &to, 1, 0));
    bool connected = false;
    bool dropped = false;
    Clock::time_point connectedAt{};
    ServiceUntil(
        raw,
        [&](const ENetEvent& e)
        {
            if (e.type == ENET_EVENT_TYPE_CONNECT)
            {
                connected = true;
                connectedAt = Clock::now();
            }
            dropped |= e.type == ENET_EVENT_TYPE_DISCONNECT;
        },
        [&] { return dropped; },
        6000);
    ASSERT_TRUE(connected);
    ASSERT_TRUE(dropped);
    EXPECT_LT(Clock::now() - connectedAt, std::chrono::milliseconds(4000));
    enet_host_destroy(raw);
    enet_deinitialize();
}

// Von einer Adresse nimmt der Host hoechstens zwei Peers an; der Gast von einer anderen kommt durch.
TEST(NetSession, EineAdresseBelegtNichtAllePlaetze) {
    auto host = NetSession::Host(0, LocalHello(), kLoopback);
    ASSERT_EQ(0, enet_initialize());
    ENetHost* raw = RawHost(kOtherLoopback, 8);
    ASSERT_NE(nullptr, raw);
    ENetAddress to{};
    enet_address_set_host_ip(&to, kLoopback);
    to.port = host->BoundPort();
    for (int i = 0; i < 8; ++i)
    {
        ASSERT_NE(nullptr, enet_host_connect(raw, &to, 1, 0));
    }
    int connects = 0;
    ServiceUntil(
        raw, [&](const ENetEvent& e) { connects += e.type == ENET_EVENT_TYPE_CONNECT; }, [] { return false; }, 1000);
    EXPECT_EQ(2, connects);

    auto guest = NetSession::Join(kLoopback, host->BoundPort(), LocalHello(), host->SessionCode());
    EXPECT_TRUE(WaitFor([&] { return IsConnected(*host) && IsConnected(*guest); }, 2000))
        << host->CloseReason() << " / " << guest->CloseReason();
    enet_host_destroy(raw);
    enet_deinitialize();
}

namespace {

// Roher Server und Client fuer die ENet-Haertung (COOP-Abweichung in peer.c).
struct RawPair
{
    ENetHost* server = nullptr;
    ENetHost* client = nullptr;
    ENetPeer* toServer = nullptr;
    ENetPeer* serverPeer = nullptr;
};

RawPair RawConnect()
{
    RawPair r;
    r.server = RawHost(kLoopback, 1);
    r.client = RawHost(nullptr, 1);
    ENetAddress bound{};
    enet_socket_get_address(r.server->socket, &bound);
    ENetAddress to{};
    enet_address_set_host_ip(&to, kLoopback);
    to.port = bound.port;
    r.toServer = enet_host_connect(r.client, &to, 1, 0);
    bool clientUp = false;
    for (int i = 0; i < 400 && !(clientUp && r.serverPeer); ++i)
    {
        ENetEvent e;
        while (enet_host_service(r.server, &e, 2) > 0)
        {
            if (e.type == ENET_EVENT_TYPE_CONNECT)
            {
                r.serverPeer = e.peer;
            }
        }
        while (enet_host_service(r.client, &e, 2) > 0)
        {
            clientUp |= e.type == ENET_EVENT_TYPE_CONNECT;
        }
    }
    return r;
}

} // namespace

TEST(EnetHaertung, NurZuverlaessigePaketeKommenAn) {
    ASSERT_EQ(0, enet_initialize());
    RawPair r = RawConnect();
    ASSERT_NE(nullptr, r.serverPeer);
    for (int i = 0; i < 10; ++i)
    {
        SendBytes(r.toServer, {1, 2, 3}, 0);
        SendBytes(r.toServer, {4, 5, 6}, ENET_PACKET_FLAG_UNSEQUENCED);
    }
    SendBytes(r.toServer, {7, 8, 9});
    enet_host_flush(r.client);
    std::vector<u8> firstBytes;
    const auto deadline = Clock::now() + std::chrono::milliseconds(500);
    while (Clock::now() < deadline)
    {
        ENetEvent e;
        while (enet_host_service(r.server, &e, 2) > 0)
        {
            if (e.type == ENET_EVENT_TYPE_RECEIVE)
            {
                firstBytes.push_back(e.packet->data[0]);
                enet_packet_destroy(e.packet);
            }
        }
        while (enet_host_service(r.client, &e, 2) > 0) {}
    }
    EXPECT_EQ(std::vector<u8>{7}, firstBytes);
    enet_host_destroy(r.client);
    enet_host_destroy(r.server);
    enet_deinitialize();
}

namespace {

struct EmptyBurst
{
    int received = 0;
    size_t maxWaiting = 0;
    size_t waitingAtEnd = 0;
};

// Schickt count leere zuverlaessige Pakete und bedient beide Seiten, bis alle da sind oder ms vergehen.
EmptyBurst SendEmptyBurst(size_t maximumWaitingData, int count, int ms)
{
    EmptyBurst b;
    RawPair r = RawConnect();
    if (!r.serverPeer)
    {
        return b;
    }
    r.server->maximumWaitingData = maximumWaitingData;
    for (int i = 0; i < count; ++i)
    {
        SendBytes(r.toServer, {});
    }
    const auto deadline = Clock::now() + std::chrono::milliseconds(ms);
    while (b.received < count && Clock::now() < deadline)
    {
        ENetEvent e;
        while (enet_host_service(r.server, &e, 1) > 0)
        {
            b.maxWaiting = (std::max)(b.maxWaiting, r.serverPeer->totalWaitingData);
            if (e.type == ENET_EVENT_TYPE_RECEIVE)
            {
                ++b.received;
                enet_packet_destroy(e.packet);
            }
        }
        while (enet_host_service(r.client, &e, 1) > 0) {}
    }
    b.waitingAtEnd = r.serverPeer->totalWaitingData;
    enet_host_destroy(r.client);
    enet_host_destroy(r.server);
    return b;
}

} // namespace

// Leere Pakete belegen den Wartepuffer mit ihrem Verwaltungsaufwand; ohne die
// Abweichung bliebe totalWaitingData bei 0 und maximumWaitingData griffe nie.
TEST(EnetHaertung, LeerePaketeZaehlenImWartepuffer) {
    ASSERT_EQ(0, enet_initialize());
    const EmptyBurst b = SendEmptyBurst(1024 * 1024, 300, 5000);
    EXPECT_EQ(300, b.received);
    EXPECT_GT(b.maxWaiting, 0u);
    EXPECT_EQ(0u, b.waitingAtEnd); // Zu- und Abschlag passen zusammen
    enet_deinitialize();
}

TEST(EnetHaertung, WartepufferGrenzeGiltAuchFuerLeerePakete) {
    ASSERT_EQ(0, enet_initialize());
    const EmptyBurst b = SendEmptyBurst(1024, 300, 1000);
    EXPECT_GT(b.received, 0); // die Grenze drosselt, die Verbindung bleibt
    EXPECT_GT(b.maxWaiting, 0u);
    EXPECT_LT(b.maxWaiting, 1024u + 512u);
    enet_deinitialize();
}

namespace {

struct SideResult
{
    u64 inputHash = 0;
    std::optional<u32> firstMismatch;
    size_t pending = 0;
    bool ok = false;
    std::string error;
};

// Ein Lockstep-Teilnehmer wie spaeter im Spiel: je Takt ein lokales Pad senden,
// auf das entfernte warten, verbrauchen, alle 30 Takte eine Pruefsumme.
SideResult RunSide(NetSession& s, u32 slot, u32 seed, u32 ticks, u32 corruptFrom)
{
    constexpr u32 kDelay = 3;
    constexpr u32 kInterval = 30;
    SideResult r;
    Netplay::Lockstep lockstep(slot, kDelay);
    Netplay::StateHasher hasher;
    Netplay::ChecksumLedger ledger;
    u32 lcg = seed;
    u32 remoteChecksums = 0;
    const auto deadline = Clock::now() + std::chrono::seconds(60);

    auto pump = [&]() -> bool
    {
        Netplay::Message m;
        while (s.Poll(m))
        {
            if (auto* in = std::get_if<Netplay::InputMsg>(&m))
            {
                if (!lockstep.OnRemote(in->frame, in->pad))
                {
                    r.error = "OnRemote abgelehnt: " + std::to_string(in->frame);
                    return false;
                }
            }
            else if (auto* c = std::get_if<Netplay::ChecksumMsg>(&m))
            {
                ledger.Remote(c->simFrame, c->hash);
                ++remoteChecksums;
            }
        }
        if (s.State() != NetState::Connected)
        {
            r.error = "Verbindung weg: " + s.CloseReason();
            return false;
        }
        if (Clock::now() > deadline)
        {
            r.error = "Zeitlimit";
            return false;
        }
        return true;
    };

    for (u32 tick = 0; tick < ticks; ++tick)
    {
        lcg = lcg * 1664525u + 1013904223u;
        const u32 frame = lockstep.ScheduleLocal(lcg);
        s.Send(Netplay::InputMsg{frame, lcg, 0});
        while (!lockstep.Ready())
        {
            if (!pump())
            {
                return r;
            }
            std::this_thread::yield();
        }
        const Netplay::FramePads pads = lockstep.Consume();
        hasher.AddU32(pads.pad[0]);
        hasher.AddU32(pads.pad[1]);
        if (tick >= corruptFrom)
        {
            hasher.AddU8(0x5A); // eingeschleuste Abweichung
        }
        if (Netplay::IsChecksumFrame(tick, kInterval))
        {
            ledger.Local(tick, hasher.Value());
            s.Send(Netplay::ChecksumMsg{tick, hasher.Value()});
        }
    }

    const u32 expectedChecksums = (ticks + kInterval - 1) / kInterval;
    while (remoteChecksums < expectedChecksums)
    {
        if (!pump())
        {
            return r;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    r.inputHash = hasher.Value();
    r.firstMismatch = ledger.FirstMismatch();
    r.pending = ledger.Pending();
    r.ok = true;
    return r;
}

std::pair<SideResult, SideResult> RunBothSides(u32 ticks, u32 guestCorruptFrom)
{
    Pair p = Connect();
    SideResult host, guest;
    if (!IsConnected(*p.host) || !IsConnected(*p.guest))
    {
        host.error = guest.error = "kein Handshake";
        return {host, guest};
    }
    std::thread th([&] { host = RunSide(*p.host, 0, 12345u, ticks, ~0u); });
    std::thread tg([&] { guest = RunSide(*p.guest, 1, 67890u, ticks, guestCorruptFrom); });
    th.join();
    tg.join();
    return {host, guest};
}

} // namespace

TEST(NetSession, ZweiThreadsImLockstep) {
    const auto [host, guest] = RunBothSides(2000, ~0u);
    ASSERT_TRUE(host.ok) << host.error;
    ASSERT_TRUE(guest.ok) << guest.error;
    EXPECT_EQ(host.inputHash, guest.inputHash);
    EXPECT_FALSE(host.firstMismatch.has_value());
    EXPECT_FALSE(guest.firstMismatch.has_value());
    EXPECT_EQ(0u, host.pending);
    EXPECT_EQ(0u, guest.pending);
}

TEST(NetSession, EingeschleusteAbweichungWirdAmSelbenFrameErkannt) {
    const auto [host, guest] = RunBothSides(2000, 600);
    ASSERT_TRUE(host.ok) << host.error;
    ASSERT_TRUE(guest.ok) << guest.error;
    ASSERT_TRUE(host.firstMismatch.has_value());
    ASSERT_TRUE(guest.firstMismatch.has_value());
    EXPECT_EQ(600u, *host.firstMismatch);
    EXPECT_EQ(600u, *guest.firstMismatch);
}

int main(int argc, char* argv[])
{
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
