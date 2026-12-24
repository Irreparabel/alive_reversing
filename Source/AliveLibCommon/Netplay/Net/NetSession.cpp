#include "NetSession.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <deque>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>
#include <vector>

#include "../Handshake.hpp"
#include "SessionAuth.hpp"

#include <enet/enet.h>

// COOP: siehe NetSession.hpp.
namespace Netplay {

namespace {

using Clock = std::chrono::steady_clock;

constexpr enet_uint8 kChannel = 0;
constexpr size_t kHostPeers = 16;            // Gast, Abgelehnte und Fremde; je Adresse hoechstens kMaxPeersPerAddress
constexpr size_t kMaxPeersPerAddress = 2;    // ENet duplicatePeers: eine Adresse kann nicht alle Plaetze belegen
constexpr size_t kMaxPacketSize = 256;       // groesste Nachricht: Challenge/Auth, 33 Bytes
constexpr size_t kMaxWaitingData = 128 * 1024; // je Peer, Daten plus Verwaltungsaufwand (enet/peer.c); gut 1000 Nachrichten
constexpr size_t kMaxIncoming = 8192;        // eigene Warteschlange bis zum naechsten Poll
constexpr u32 kHandshakeTimeoutMs = 3000;    // so lange darf ein frischer Peer bis zum abgeschlossenen Handshake brauchen
constexpr u32 kRejectLingerMs = 1000;        // so lange bekommt ein Abgelehnter, um die Ablehnung abzuholen
constexpr u32 kMaxAuthFailures = 5;          // danach nimmt der Host in diesem Lauf niemanden mehr an
constexpr u32 kCloseFlushMs = 1000;          // so lange wartet der Destruktor nach Close auf die Zustellung

const char* const kTextLost = "Verbindung zum Mitspieler verloren.";
const char* const kTextBye = "Mitspieler hat die Sitzung beendet.";
const char* const kTextInvalid = "Ung\xc3\xbcltige Daten vom Mitspieler.";
const char* const kTextLocked = "Zu viele falsche Sitzungscodes \xe2\x80\x93 der Host nimmt in diesem Lauf keine Mitspieler mehr an.";
const char* const kTextNoCode = "Kein Sitzungscode angegeben: Bitte den Code des Hosts mit -code=XXXXXXXX angeben.";
const char* const kTextBadCode = "Ung\xc3\xbcltiger Sitzungscode: Er besteht aus 8 Zeichen, ohne 0, O, 1 und I.";
const char* const kTextNoRandom = "Kein Sitzungscode: Der Zufallsgenerator des Betriebssystems ist nicht verf\xc3\xbcgbar.";

// enet_initialize/enet_deinitialize fuer mehrere Sitzungen in einem Prozess.
std::mutex gEnetInitMutex;
u32 gEnetInitCount = 0;

bool AcquireEnet()
{
    std::lock_guard<std::mutex> lock(gEnetInitMutex);
    if (gEnetInitCount == 0 && enet_initialize() != 0)
    {
        return false;
    }
    ++gEnetInitCount;
    return true;
}

void ReleaseEnet()
{
    std::lock_guard<std::mutex> lock(gEnetInitMutex);
    if (gEnetInitCount > 0 && --gEnetInitCount == 0)
    {
        enet_deinitialize();
    }
}

void SendRaw(ENetPeer* peer, const Message& m)
{
    const std::vector<u8> bytes = Encode(m);
    ENetPacket* packet = enet_packet_create(bytes.data(), bytes.size(), ENET_PACKET_FLAG_RELIABLE);
    if (packet && enet_peer_send(peer, kChannel, packet) != 0)
    {
        enet_packet_destroy(packet);
    }
}

// Feldwerte, die Decode nicht prueft (Protocol.hpp). level/path/camera prueft
// der Sitzungsstart in der Engine, die die gueltigen Bereiche kennt.
bool ValidStartSession(const StartSession& s)
{
    return s.inputDelay >= 1 && s.inputDelay <= 10 && s.checksumInterval != 0 && s.startInMap <= 1 && s.loadSave <= 1;
}

} // namespace

struct NetSession::Impl
{
    enum class Role
    {
        Host,
        Guest
    };

    struct Pending
    {
        ENetPeer* peer;
        Clock::time_point since;   // Verbindungsaufbau; der ganze Handshake muss in kHandshakeTimeoutMs fertig sein
        bool challenged = false;   // Hello geprueft, Challenge gesendet, Auth erwartet
        std::array<u8, kNonceSize> nonce{};
    };

    struct Closing
    {
        ENetPeer* peer;
        Clock::time_point since;
    };

    Role mRole = Role::Host;
    Hello mLocal{};
    bool mEnetAcquired = false;
    ENetHost* mHost = nullptr;
    u16 mBoundPort = 0;

    // Nur der Netzwerk-Thread (bzw. vor seinem Start der Erzeuger).
    ENetPeer* mPartner = nullptr;
    std::vector<Pending> mPending;
    std::vector<Closing> mClosing; // abgelehnt, bekommen noch kRejectLingerMs fuer die Ablehnung
    std::string mCode;             // Host: erzeugt; Gast: normalisierte Eingabe
    u32 mAuthFailures = 0;
    bool mLocked = false;
    bool mAnswered = false;        // Gast: Auth gesendet
    std::string mJoinHost;
    u16 mJoinPort = 0;
    Clock::time_point mConnectDeadline;
    bool mByeSent = false;
    bool mPartnerGone = false;

    std::thread mThread;
    std::atomic<bool> mStop{false};

    mutable std::mutex mMutex;
    // Unter mMutex:
    NetState mState = NetState::Connecting;
    std::string mReason;
    std::deque<Message> mOut;
    std::deque<Message> mIn;
    bool mCloseRequested = false;
    bool mCloseWhileConnected = false; // dann geht noch ein Bye hinaus
    u8 mByeReason = 0;
    u8 mSession = 0;
    std::string mPeerAddress;

    // Unter mMutex aufrufen.
    void RememberPeerLocked(const ENetPeer* peer)
    {
        char ip[64] = {};
        if (peer && enet_address_get_host_ip(&peer->address, ip, sizeof(ip)) == 0)
        {
            mPeerAddress = ip;
        }
    }

    ~Impl()
    {
        if (mHost)
        {
            enet_host_destroy(mHost); // setzt alle Peers stumm zurueck
        }
        if (mEnetAcquired)
        {
            ReleaseEnet();
        }
    }

    // Erster Grund gewinnt. Unter mMutex aufrufen.
    void SetClosedLocked(const std::string& reason)
    {
        if (mState != NetState::Closed)
        {
            mState = NetState::Closed;
            mReason = reason;
        }
    }

    void Fail(const std::string& reason)
    {
        std::lock_guard<std::mutex> lock(mMutex);
        SetClosedLocked(reason);
    }

    NetState StateNow() const
    {
        std::lock_guard<std::mutex> lock(mMutex);
        return mState;
    }

    std::string ConnectFailText() const
    {
        return "Keine Verbindung zu " + mJoinHost + ":" + std::to_string(mJoinPort) + ".";
    }

    void LimitHost()
    {
        mHost->maximumPacketSize = kMaxPacketSize;
        mHost->maximumWaitingData = kMaxWaitingData;
    }

    // Die Gegenstelle hat gegen das Protokoll verstossen: sofort trennen.
    void Violation()
    {
        Fail(kTextInvalid);
        if (mPartner)
        {
            enet_peer_disconnect_now(mPartner, 0);
            mPartner = nullptr;
        }
    }

    // Schickt die Ablehnung und gibt dem Peer kRejectLingerMs, sie abzuholen.
    void RejectPending(std::vector<Pending>::iterator it, RejectReason reason)
    {
        ENetPeer* peer = it->peer;
        mPending.erase(it);
        SendRaw(peer, Reject{reason});
        enet_peer_disconnect_later(peer, 0);
        mClosing.push_back({peer, Clock::now()});
    }

    void DropPending(std::vector<Pending>::iterator it)
    {
        ENetPeer* peer = it->peer;
        mPending.erase(it);
        enet_peer_disconnect_now(peer, 0);
    }

    bool MacMatches(const Pending& p, const AuthMsg& auth, bool& computed) const
    {
        Mac expected{};
        computed = HmacSha256(reinterpret_cast<const u8*>(mCode.data()), mCode.size(), p.nonce.data(), p.nonce.size(), expected);
        return computed && ConstantTimeEqual(expected.data(), auth.mac.data(), expected.size());
    }

    // Nachricht des Partners nach dem Handshake.
    void OnPartnerMessage(const Message& m)
    {
        bool allowed = false;
        if (std::holds_alternative<InputMsg>(m) || std::holds_alternative<ChecksumMsg>(m) || std::holds_alternative<DesyncMsg>(m) || std::holds_alternative<Bye>(m))
        {
            allowed = true;
        }
        else if (const auto* s = std::get_if<StartSession>(&m))
        {
            allowed = mRole == Role::Guest && ValidStartSession(*s);
        }
        else if (std::holds_alternative<SaveChunk>(m))
        {
            allowed = mRole == Role::Guest;
        }

        if (!allowed)
        {
            Violation();
            return;
        }

        std::lock_guard<std::mutex> lock(mMutex);
        if (mIn.size() >= kMaxIncoming)
        {
            SetClosedLocked(kTextInvalid);
            enet_peer_disconnect_now(mPartner, 0);
            mPartner = nullptr;
            return;
        }
        mIn.push_back(m);
        if (std::holds_alternative<Bye>(m))
        {
            SetClosedLocked(kTextBye);
        }
    }

    void HostOnReceive(ENetPeer* peer, const Message* m)
    {
        if (peer == mPartner)
        {
            if (!m)
            {
                Violation();
                return;
            }
            OnPartnerMessage(*m);
            return;
        }

        auto it = mPending.begin();
        while (it != mPending.end() && it->peer != peer)
        {
            ++it;
        }
        if (it == mPending.end())
        {
            return; // abgelehnter Peer, der noch getrennt wird
        }

        // Schritt 1: Hello pruefen, dann Challenge mit frischer Nonce.
        if (!it->challenged)
        {
            const Hello* hello = m ? std::get_if<Hello>(m) : nullptr;
            if (!hello)
            {
                DropPending(it);
                return;
            }
            if (const auto reason = CheckHello(*hello, mLocal))
            {
                RejectPending(it, *reason);
                return;
            }
            if (mLocked)
            {
                RejectPending(it, RejectReason::Locked);
                return;
            }
            if (mPartner || StateNow() != NetState::Connecting)
            {
                RejectPending(it, RejectReason::Busy); // ohne Challenge: zaehlt nicht als Fehlversuch
                return;
            }
            if (!OsRandom(it->nonce.data(), it->nonce.size()))
            {
                DropPending(it);
                return;
            }
            it->challenged = true;
            SendRaw(peer, Challenge{it->nonce});
            return;
        }

        // Schritt 2: Auth muss HMAC-SHA256(Code, Nonce) sein.
        const AuthMsg* auth = m ? std::get_if<AuthMsg>(m) : nullptr;
        if (!auth)
        {
            DropPending(it);
            return;
        }
        bool computed = false;
        if (!MacMatches(*it, *auth, computed))
        {
            if (!computed)
            {
                DropPending(it); // eigene Kryptografie versagt: kein Fehlversuch des Gastes
                return;
            }
            if (++mAuthFailures >= kMaxAuthFailures)
            {
                mLocked = true;
                RejectPending(it, RejectReason::Locked);
                std::lock_guard<std::mutex> lock(mMutex);
                if (mState == NetState::Connecting)
                {
                    SetClosedLocked(kTextLocked);
                }
                return;
            }
            RejectPending(it, RejectReason::Code);
            return;
        }

        bool welcome = false;
        {
            std::lock_guard<std::mutex> lock(mMutex);
            if (mState == NetState::Connecting && !mPartner)
            {
                mState = NetState::Connected;
                RememberPeerLocked(peer);
                welcome = true;
            }
        }

        if (!welcome)
        {
            RejectPending(it, RejectReason::Busy);
            return;
        }

        mPending.erase(it);
        mPartner = peer;
        SendRaw(peer, Welcome{1});
    }

    void GuestOnReceive(ENetPeer* peer, const Message* m)
    {
        if (peer != mPartner)
        {
            return;
        }
        if (!m)
        {
            Violation();
            return;
        }

        if (StateNow() == NetState::Connecting)
        {
            if (const auto* c = std::get_if<Challenge>(m))
            {
                Mac mac{};
                if (mAnswered || !HmacSha256(reinterpret_cast<const u8*>(mCode.data()), mCode.size(), c->nonce.data(), c->nonce.size(), mac))
                {
                    Violation();
                    return;
                }
                mAnswered = true;
                SendRaw(peer, AuthMsg{mac});
                return;
            }
            if (const auto* w = std::get_if<Welcome>(m))
            {
                if (!mAnswered || w->guestSlot != 1)
                {
                    Violation();
                    return;
                }
                std::lock_guard<std::mutex> lock(mMutex);
                if (mState == NetState::Connecting)
                {
                    mState = NetState::Connected;
                    RememberPeerLocked(peer);
                }
                return;
            }
            if (const auto* r = std::get_if<Reject>(m))
            {
                Fail(RejectText(r->reason));
                enet_peer_disconnect(peer, 0);
                mPartner = nullptr;
                return;
            }
            Violation();
            return;
        }

        OnPartnerMessage(*m);
    }

    void OnEvent(const ENetEvent& e)
    {
        switch (e.type)
        {
            case ENET_EVENT_TYPE_CONNECT:
                enet_peer_timeout(e.peer, 0, 5000, 10000);
                if (mRole == Role::Host)
                {
                    // Auch bei stehender Verbindung annehmen: ein zweiter Gast bekommt Busy.
                    if (StateNow() == NetState::Closed)
                    {
                        enet_peer_disconnect_now(e.peer, 0);
                        return;
                    }
                    mPending.push_back({e.peer, Clock::now()});
                }
                else if (e.peer == mPartner)
                {
                    SendRaw(e.peer, mLocal);
                }
                return;

            case ENET_EVENT_TYPE_DISCONNECT:
                if (e.peer == mPartner)
                {
                    mPartner = nullptr;
                    mPartnerGone = true;
                    const bool handshaken = mRole == Role::Host || StateNow() != NetState::Connecting;
                    Fail(handshaken ? kTextLost : ConnectFailText());
                }
                for (auto it = mPending.begin(); it != mPending.end(); ++it)
                {
                    if (it->peer == e.peer)
                    {
                        mPending.erase(it);
                        break;
                    }
                }
                for (auto it = mClosing.begin(); it != mClosing.end(); ++it)
                {
                    if (it->peer == e.peer)
                    {
                        mClosing.erase(it);
                        break;
                    }
                }
                return;

            case ENET_EVENT_TYPE_RECEIVE:
            {
                Message m;
                const bool ok = e.channelID == kChannel && Decode(e.packet->data, e.packet->dataLength, m);
                enet_packet_destroy(e.packet);
                if (mRole == Role::Host)
                {
                    HostOnReceive(e.peer, ok ? &m : nullptr);
                }
                else
                {
                    GuestOnReceive(e.peer, ok ? &m : nullptr);
                }
                return;
            }

            default:
                return;
        }
    }

    // Gibt ausgehende Nachrichten an ENet; nach Close zuletzt das Bye.
    void FlushOutgoing()
    {
        std::deque<Message> out;
        bool sendBye = false;
        u8 byeReason = 0;
        {
            std::lock_guard<std::mutex> lock(mMutex);
            out.swap(mOut);
            if (mCloseRequested && mCloseWhileConnected && !mByeSent)
            {
                sendBye = true;
                byeReason = mByeReason;
                mByeSent = true;
            }
        }

        if (!mPartner)
        {
            return;
        }
        for (const Message& m : out)
        {
            SendRaw(mPartner, m);
        }
        if (sendBye)
        {
            SendRaw(mPartner, Bye{byeReason});
            enet_peer_disconnect_later(mPartner, 0);
        }
    }

    void CheckTimeouts()
    {
        const auto now = Clock::now();
        if (mRole == Role::Guest && mPartner && StateNow() == NetState::Connecting && now >= mConnectDeadline)
        {
            Fail(ConnectFailText());
            enet_peer_reset(mPartner);
            mPartner = nullptr;
        }

        for (auto it = mPending.begin(); it != mPending.end();)
        {
            if (now - it->since >= std::chrono::milliseconds(kHandshakeTimeoutMs))
            {
                enet_peer_disconnect_now(it->peer, 0);
                it = mPending.erase(it);
            }
            else
            {
                ++it;
            }
        }

        // Abgelehnte belegen ihren Platz nicht bis zum ENet-Zeitlimit.
        for (auto it = mClosing.begin(); it != mClosing.end();)
        {
            if (now - it->since >= std::chrono::milliseconds(kRejectLingerMs))
            {
                enet_peer_reset(it->peer);
                it = mClosing.erase(it);
            }
            else
            {
                ++it;
            }
        }

        // Nach eigenem Close niemanden mehr warten lassen; ohne Handshake auch den Partner nicht.
        bool closeRequested = false;
        bool closeWhileConnected = false;
        {
            std::lock_guard<std::mutex> lock(mMutex);
            closeRequested = mCloseRequested;
            closeWhileConnected = mCloseWhileConnected;
        }
        if (closeRequested)
        {
            for (const Pending& p : mPending)
            {
                enet_peer_disconnect_now(p.peer, 0);
            }
            mPending.clear();
            if (mPartner && !closeWhileConnected)
            {
                enet_peer_disconnect_now(mPartner, 0);
                mPartner = nullptr;
            }
        }
    }

    // Nach Close mit stehender Verbindung: erst Bye zustellen, dann aufhoeren.
    bool StillFlushing() const
    {
        bool closeWhileConnected = false;
        {
            std::lock_guard<std::mutex> lock(mMutex);
            closeWhileConnected = mCloseRequested && mCloseWhileConnected;
        }
        if (!closeWhileConnected || !mPartner || mPartnerGone)
        {
            return false;
        }
        return true; // Bye noch nicht gesendet oder die Trennung noch nicht bestaetigt
    }

    void Run()
    {
        if (mRole == Role::Guest)
        {
            ENetAddress to{};
            if (enet_address_set_host(&to, mJoinHost.c_str()) != 0)
            {
                Fail(ConnectFailText());
            }
            else
            {
                to.port = mJoinPort;
                mPartner = enet_host_connect(mHost, &to, 1, 0);
                if (!mPartner)
                {
                    Fail(ConnectFailText());
                }
                else
                {
                    enet_peer_timeout(mPartner, 0, 5000, 10000);
                }
            }
        }

        Clock::time_point stopDeadline{};
        bool stopping = false;
        while (true)
        {
            if (mStop.load())
            {
                if (!stopping)
                {
                    stopping = true;
                    stopDeadline = Clock::now() + std::chrono::milliseconds(kCloseFlushMs);
                }
                // Nach Close das Bye noch zustellen, sonst sofort aufhoeren.
                if (!StillFlushing() || Clock::now() >= stopDeadline)
                {
                    break;
                }
            }

            FlushOutgoing();
            CheckTimeouts();

            ENetEvent e;
            int r = enet_host_service(mHost, &e, 2);
            while (r > 0)
            {
                OnEvent(e);
                r = enet_host_check_events(mHost, &e);
            }
            if (r < 0)
            {
                Fail(kTextLost);
                break;
            }
        }
    }
};

NetSession::NetSession(std::unique_ptr<Impl> impl)
    : mImpl(std::move(impl))
{
}

NetSession::~NetSession()
{
    mImpl->mStop = true;
    if (mImpl->mThread.joinable())
    {
        mImpl->mThread.join();
    }
}

std::unique_ptr<NetSession> NetSession::Host(u16 port, const Hello& local, const char* bindAddr)
{
    auto impl = std::make_unique<Impl>();
    impl->mRole = Impl::Role::Host;
    impl->mLocal = local;

    impl->mCode = MakeSessionCode();
    if (impl->mCode.empty())
    {
        impl->Fail(kTextNoRandom);
        return std::unique_ptr<NetSession>(new NetSession(std::move(impl)));
    }

    impl->mEnetAcquired = AcquireEnet();
    if (!impl->mEnetAcquired)
    {
        impl->Fail(kTextLost);
        return std::unique_ptr<NetSession>(new NetSession(std::move(impl)));
    }

    ENetAddress address{};
    address.host = ENET_HOST_ANY;
    address.port = port;
    if (bindAddr && enet_address_set_host_ip(&address, bindAddr) != 0)
    {
        impl->Fail(std::string("Adresse ") + bindAddr + " ist ung\xc3\xbcltig.");
        return std::unique_ptr<NetSession>(new NetSession(std::move(impl)));
    }

    impl->mHost = enet_host_create(&address, kHostPeers, 1, 0, 0);
    if (!impl->mHost)
    {
        impl->Fail("Port " + std::to_string(port) + " ist belegt.");
        return std::unique_ptr<NetSession>(new NetSession(std::move(impl)));
    }
    impl->LimitHost();
    impl->mHost->duplicatePeers = kMaxPeersPerAddress;

    ENetAddress bound{};
    if (enet_socket_get_address(impl->mHost->socket, &bound) == 0)
    {
        impl->mBoundPort = bound.port;
    }

    Impl* raw = impl.get();
    impl->mThread = std::thread([raw] { raw->Run(); });
    return std::unique_ptr<NetSession>(new NetSession(std::move(impl)));
}

std::unique_ptr<NetSession> NetSession::Join(const std::string& host, u16 port, const Hello& local, const std::string& code, u32 connectTimeoutMs)
{
    auto impl = std::make_unique<Impl>();
    impl->mRole = Impl::Role::Guest;
    impl->mLocal = local;
    impl->mCode = NormalizeSessionCode(code);
    impl->mJoinHost = host;
    impl->mJoinPort = port;
    impl->mConnectDeadline = Clock::now() + std::chrono::milliseconds(connectTimeoutMs);

    // Vor dem Verbinden: ein Tippfehler darf keinen Fehlversuch beim Host kosten.
    if (!IsValidSessionCode(impl->mCode))
    {
        impl->Fail(impl->mCode.empty() ? kTextNoCode : kTextBadCode);
        return std::unique_ptr<NetSession>(new NetSession(std::move(impl)));
    }

    impl->mEnetAcquired = AcquireEnet();
    if (impl->mEnetAcquired)
    {
        impl->mHost = enet_host_create(nullptr, 1, 1, 0, 0);
    }
    if (!impl->mHost)
    {
        impl->Fail(impl->ConnectFailText());
        return std::unique_ptr<NetSession>(new NetSession(std::move(impl)));
    }
    impl->LimitHost();

    // Namensaufloesung und Verbindungsaufbau im Thread, damit Join nicht blockiert.
    Impl* raw = impl.get();
    impl->mThread = std::thread([raw] { raw->Run(); });
    return std::unique_ptr<NetSession>(new NetSession(std::move(impl)));
}

NetState NetSession::State() const
{
    return mImpl->StateNow();
}

std::string NetSession::CloseReason() const
{
    std::lock_guard<std::mutex> lock(mImpl->mMutex);
    return mImpl->mReason;
}

u16 NetSession::BoundPort() const
{
    return mImpl->mBoundPort;
}

const std::string& NetSession::SessionCode() const
{
    static const std::string kNone;
    return mImpl->mRole == Impl::Role::Host ? mImpl->mCode : kNone;
}

std::string NetSession::PeerAddress() const
{
    std::lock_guard<std::mutex> lock(mImpl->mMutex);
    return mImpl->mPeerAddress;
}

void NetSession::Send(const Message& m)
{
    std::lock_guard<std::mutex> lock(mImpl->mMutex);
    if (mImpl->mState != NetState::Connected)
    {
        return;
    }

    Message stamped = m;
    if (auto* in = std::get_if<InputMsg>(&stamped))
    {
        in->session = mImpl->mSession;
    }
    else if (auto* c = std::get_if<ChecksumMsg>(&stamped))
    {
        c->session = mImpl->mSession;
    }
    else if (auto* d = std::get_if<DesyncMsg>(&stamped))
    {
        d->session = mImpl->mSession;
    }
    else if (std::holds_alternative<StartSession>(stamped) && mImpl->mRole == Impl::Role::Host)
    {
        ++mImpl->mSession;
    }
    mImpl->mOut.push_back(stamped);
}

bool NetSession::Poll(Message& out)
{
    std::lock_guard<std::mutex> lock(mImpl->mMutex);
    while (!mImpl->mIn.empty())
    {
        Message m = mImpl->mIn.front();
        mImpl->mIn.pop_front();

        std::optional<u8> session;
        if (const auto* in = std::get_if<InputMsg>(&m))
        {
            session = in->session;
        }
        else if (const auto* c = std::get_if<ChecksumMsg>(&m))
        {
            session = c->session;
        }
        else if (const auto* d = std::get_if<DesyncMsg>(&m))
        {
            session = d->session;
        }

        if (session)
        {
            if (*session != mImpl->mSession)
            {
                continue; // Nachzuegler einer frueheren Sitzung (u8, laeuft nach 256 Sitzungen ueber: unschaedlich)
            }
        }
        else if (std::holds_alternative<StartSession>(m))
        {
            ++mImpl->mSession;
        }

        out = m;
        return true;
    }
    return false;
}

void NetSession::Close(u8 byeReason)
{
    std::lock_guard<std::mutex> lock(mImpl->mMutex);
    if (mImpl->mCloseRequested)
    {
        return;
    }
    mImpl->mCloseRequested = true;
    mImpl->mByeReason = byeReason;
    // Ein Bye geht nur hinaus, wenn die Verbindung steht.
    mImpl->mCloseWhileConnected = mImpl->mState == NetState::Connected;
    mImpl->SetClosedLocked("");
}

} // namespace Netplay
