#include <gmock/gmock.h>

#include <atomic>
#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "Netplay/Handshake.hpp"
#include "Netplay/Lockstep.hpp"
#include "Netplay/Net/NetSession.hpp"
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
    p.guest = NetSession::Join(kLoopback, p.host->BoundPort(), LocalHello());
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
    auto guest = NetSession::Join(kLoopback, host->BoundPort(), LocalHello());
    ASSERT_NE(nullptr, guest);
    EXPECT_TRUE(WaitFor([&] { return IsConnected(*host) && IsConnected(*guest); }, 2000))
        << host->CloseReason() << " / " << guest->CloseReason();
}

TEST(NetSession, AndereExeWirdMitKlartextAbgelehnt) {
    auto host = NetSession::Host(0, LocalHello(), kLoopback);
    auto other = LocalHello();
    other.buildId ^= 1;
    auto guest = NetSession::Join(kLoopback, host->BoundPort(), other);
    ASSERT_TRUE(WaitFor([&] { return IsClosed(*guest); }, 2000));
    EXPECT_EQ(Netplay::RejectText(Netplay::RejectReason::Build), guest->CloseReason());
    EXPECT_EQ(NetState::Connecting, host->State()); // Der Host wartet weiter auf einen passenden Gast.
}

TEST(NetSession, ZweiterGastIstBusy) {
    Pair p = Connect();
    ASSERT_TRUE(IsConnected(*p.host));
    ASSERT_TRUE(IsConnected(*p.guest));
    auto second = NetSession::Join(kLoopback, p.host->BoundPort(), LocalHello());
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
    auto guest = NetSession::Join(kLoopback, port, LocalHello(), 1000);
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
    ENetHost* raw = enet_host_create(nullptr, 2, 1, 0, 0);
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

    auto guest = NetSession::Join(kLoopback, host->BoundPort(), LocalHello());
    EXPECT_TRUE(WaitFor([&] { return IsConnected(*host) && IsConnected(*guest); }, 2000))
        << host->CloseReason() << " / " << guest->CloseReason();

    enet_host_destroy(raw);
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
