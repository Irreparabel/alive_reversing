#include "stdafx_ao.h"
#include "CoopNetplay.hpp"

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <thread>

#include "logger.hpp"
#include "Game.hpp"
#include "Sys.hpp"
#include "PathData.hpp"
#include "CoopState.hpp"
#include "GameAutoPlayer.hpp"
#include "../AliveLibAE/Math.hpp"
#include "../AliveLibCommon/Sys_common.hpp"
#include "../AliveLibCommon/Netplay/DataHash.hpp"
#include "../AliveLibCommon/Netplay/Handshake.hpp"
#include "../AliveLibCommon/Netplay/Lockstep.hpp"
#include "../AliveLibCommon/Netplay/NetplayInput.hpp"
#include "../AliveLibCommon/Netplay/StateHash.hpp"
#include "../AliveLibCommon/Netplay/Net/NetSession.hpp"

#ifdef _WIN32
    #include <windows.h>
#endif

namespace AO {

// COOP: die fuenf RNG-Indizes (AE-Index ueber AE_GetRndSeed/AE_SetRndSeed)
ALIVE_VAR_EXTERN(u8, sHintFlyRndSeed_4C6AA4);
ALIVE_VAR_EXTERN(u8, sLeafRandIdx_4D148C);
ALIVE_VAR_EXTERN(u8, sSlogRndSeed_9F11C4);
ALIVE_VAR_EXTERN(u8, sWellRndSeed_4D1488);

namespace {

using Clock = std::chrono::steady_clock;

constexpr u32 kJoinTimeoutMs = 10000;
constexpr int kExitOk = 0;
constexpr int kExitConnection = 4;
constexpr auto kWaitBeforePump = std::chrono::milliseconds(500);
constexpr auto kPumpInterval = std::chrono::milliseconds(10);
constexpr const char* kTextLost = "Verbindung zum Mitspieler verloren.";
constexpr const char* kTextInvalid = "Ungueltige Daten vom Mitspieler.";
constexpr const char* kTextLoadBlocked = "Laden ist im Netzwerkspiel noch nicht m\xc3\xb6glich.";

std::filesystem::path RunningExePath()
{
#ifdef _WIN32
    wchar_t buf[4096] = {};
    const DWORD len = ::GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(sizeof(buf) / sizeof(buf[0])));
    if (len == 0 || len >= sizeof(buf) / sizeof(buf[0]))
    {
        return {};
    }
    return std::filesystem::path(buf);
#else
    std::error_code ec;
    return std::filesystem::read_symlink("/proc/self/exe", ec);
#endif
}

// Was die Engine aus level/path/camera eines fremden StartSession machen darf
// (Protocol.hpp prueft keine Feldwerte, NetSession nur Delay und Intervall).
bool ValidStartMap(const Netplay::StartSession& s)
{
    if (!s.startInMap)
    {
        return true; // der Gast verwirft die Felder ohnehin, startInMap wird geloescht
    }

    const s32 level = s.level;
    if (level < static_cast<s32>(LevelIds::eRuptureFarms_1) || level > static_cast<s32>(LevelIds::eDesertEscape_15)
        || level == static_cast<s32>(LevelIds::eRemoved_7) || level == static_cast<s32>(LevelIds::eCredits_10)
        || level == static_cast<s32>(LevelIds::eRemoved_11))
    {
        return false;
    }

    if (s.path < 1 || s.path >= Path_Get_Num_Paths(static_cast<LevelIds>(level)))
    {
        return false;
    }

    const PathRoot* pRoot = Path_Get_PathRoot(level);
    if (!pRoot || !pRoot->field_0_pBlyArrayPtr || !Path_Get_Bly_Record_434650(static_cast<LevelIds>(level), s.path)->field_0_blyName)
    {
        return false;
    }

    return s.camera <= 99;
}

class CoopNetplayDriver final : public Netplay::INetplayDriver
{
public:
    explicit CoopNetplayDriver(const Netplay::NetplayArgs& args)
        : mArgs(args)
    {
    }

    bool IsHost() const
    {
        return mArgs.role == 1;
    }

    const Netplay::NetplayArgs& Args() const
    {
        return mArgs;
    }

    // Spieldaten pruefen und die Verbindung aufbauen; bei Fehlern Exit 4.
    void Start()
    {
        Netplay::Hello hello{};
        hello.magic = Netplay::kMagic;
        hello.protocolVersion = Netplay::kProtocolVersion;
        hello.buildId = Netplay::HashFile(RunningExePath());
        std::error_code ec;
        hello.dataHash = Netplay::HashGameData(std::filesystem::current_path(ec));

        char buildHex[17] = {};
        char dataHex[17] = {};
        std::snprintf(buildHex, sizeof(buildHex), "%016llx", static_cast<unsigned long long>(hello.buildId));
        std::snprintf(dataHex, sizeof(dataHex), "%016llx", static_cast<unsigned long long>(hello.dataHash));
        LOG_INFO("NETPLAY-INIT role=" << RoleName() << " build=" << buildHex << " data=" << dataHex << " delay=" << static_cast<u32>(mArgs.delay)
                                      << " checksum=" << mArgs.checksumInterval << " batch=" << (mArgs.batch ? 1 : 0) << " exitAfter=" << mArgs.exitAfter);

        // Lokal melden, statt dass der Host spaeter "Unterschiedliche Spieldaten" sagt (task-3-report).
        if (hello.buildId == 0)
        {
            Fail("Die laufende relive.exe ist nicht lesbar.");
        }
        if (hello.dataHash == 0)
        {
            Fail("Keine lesbaren Spieldaten (.lvl) im Spielverzeichnis.");
        }

        if (IsHost())
        {
            mNet = Netplay::NetSession::Host(mArgs.port, hello);
            if (mNet->State() == Netplay::NetState::Closed)
            {
                Fail(mNet->CloseReason());
            }
            LOG_INFO("NETPLAY-LOBBY role=host port=" << mNet->BoundPort() << " code=" << mNet->SessionCode());
        }
        else
        {
            mNet = Netplay::NetSession::Join(mArgs.host, mArgs.port, hello, mArgs.code, kJoinTimeoutMs);
            if (mNet->State() == Netplay::NetState::Closed)
            {
                Fail(mNet->CloseReason()); // z. B. Tippfehler im Sitzungscode
            }
            LOG_INFO("NETPLAY-LOBBY role=guest host=" << mArgs.host << " port=" << mArgs.port);
        }
    }

    // ---- INetplayDriver ----

    bool InSession() const override
    {
        return mInSession;
    }

    bool Tick(u32 localPad, u32 out[2]) override
    {
        // Genau einmal je Takt einplanen und senden, nie in der Warteschleife (task-7-review).
        const u32 frame = mLockstep->ScheduleLocal(localPad);
        mNet->Send(Netplay::InputMsg{frame, localPad, 0});

        const Clock::time_point start = Clock::now();
        bool waitingShown = false;
        for (;;)
        {
            // Zuerst den Zustand lesen, dann leeren: Nachrichten, die vor dem Closed
            // ankamen, werden noch verbraucht (der Partner endet z. B. am selben Frame).
            const bool closed = mNet->State() == Netplay::NetState::Closed;
            DrainInSession();

            if (mLockstep->Ready())
            {
                const Netplay::FramePads pads = mLockstep->Consume();
                mInputHash.AddU32(pads.pad[0]);
                mInputHash.AddU32(pads.pad[1]);
                ++mTicks;
                out[0] = pads.pad[0];
                out[1] = pads.pad[1];
                if (waitingShown)
                {
                    // Belegt im Log, dass die Seite gewartet und nicht getrennt hat (Review Focus 3).
                    const auto waitedMs = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count();
                    LOG_INFO("NETPLAY-WAITED tick=" << mTicks << " ms=" << waitedMs);
                    UpdateTitle();
                }
                return true;
            }

            if (closed)
            {
                ConnectionLost();
            }

            if (Clock::now() - start > kWaitBeforePump)
            {
                if (!waitingShown)
                {
                    waitingShown = true;
                    SetTitle(Netplay::kTitleWaitingForPartner);
                }
                SYS_EventsPump_44FF90();
                std::this_thread::sleep_for(kPumpInterval);
            }
            else
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
    }

    void OnFrameEnd() override
    {
        if (mInSession)
        {
            ++mSimFrames;

            // Quit ins Menue: beide Seiten sehen den Abfall am selben Frame, weil er aus
            // denselben Eingaben folgt. Die Verbindung bleibt offen.
            const u32 count = static_cast<u32>(Coop().mPlayers.Count());
            if (mPrevPlayerCount > 0 && count == 0)
            {
                EndSession();
            }
            else
            {
                mPrevPlayerCount = count;
            }

            if (mArgs.exitAfter != 0 && mSimFrames >= mArgs.exitAfter)
            {
                Finish(kExitOk);
            }
            return;
        }

        LobbyUpdate();
    }

    // ---- Lobby und Schranke ----

    void LobbyUpdate()
    {
        if (mNet->State() == Netplay::NetState::Closed)
        {
            ConnectionLost();
        }
        DrainOutsideSession();
        UpdateTitle();
    }

    bool Connected() const
    {
        return mNet->State() == Netplay::NetState::Connected;
    }

    void BeginSession(Netplay::MenuStartFields& fields)
    {
        Netplay::StartSession s{};
        if (IsHost())
        {
            WaitUntil([this] { return Connected(); });

            // Nachzuegler der vorigen Sitzung verwerfen.
            Netplay::Message m;
            while (mNet->Poll(m))
            {
            }

            s.inputDelay = mArgs.delay;
            s.checksumInterval = mArgs.checksumInterval;
            s.frameCount = gnFrameCount_507670;
            s.rng[0] = AE_GetRndSeed();
            s.rng[1] = sHintFlyRndSeed_4C6AA4;
            s.rng[2] = sLeafRandIdx_4D148C;
            s.rng[3] = sSlogRndSeed_9F11C4;
            s.rng[4] = sWellRndSeed_4D1488;
            s.startInMap = fields.startInMap ? 1 : 0;
            s.level = fields.level;
            s.path = fields.path;
            s.camera = fields.camera;
            s.xpos = fields.xpos;
            s.ypos = fields.ypos;
            mNet->Send(s);
            // Die eigenen Werte bleiben, wie sie sind.
        }
        else
        {
            WaitUntil([this] {
                DrainOutsideSession();
                return mPendingStart != nullptr;
            });
            s = *mPendingStart;
            mPendingStart.reset();

            if (!ValidStartMap(s))
            {
                LOG_ERROR("NETPLAY: StartSession mit ungueltiger Karte level=" << s.level << " path=" << s.path << " camera=" << s.camera);
                mNet->Close(0);
                Fail(kTextInvalid);
            }

            gnFrameCount_507670 = s.frameCount;
            AE_SetRndSeed(s.rng[0]);
            sHintFlyRndSeed_4C6AA4 = s.rng[1];
            sLeafRandIdx_4D148C = s.rng[2];
            sSlogRndSeed_9F11C4 = s.rng[3];
            sWellRndSeed_4D1488 = s.rng[4];
            Netplay::ApplyStartSession(s, fields);
        }

        LOG_INFO(Netplay::StartSessionLine(IsHost(), s));

        mLockstep = std::make_unique<Netplay::Lockstep>(IsHost() ? 0u : 1u, s.inputDelay);
        mInSession = true;
        mPrevPlayerCount = 0;
        mTitleNote.clear();
        UpdateTitle();
    }

    void ReportLoadBlocked()
    {
        LOG_WARNING("NETPLAY: " << kTextLoadBlocked);
        mTitleNote = kTextLoadBlocked;
        UpdateTitle();
    }

    // Beim Beenden ueber exit(0) aus dem Spiel (Quit im Menue, Fenster schliessen).
    void OnProcessExit()
    {
        WriteSummary(kExitOk);
        ShutdownNet();
    }

private:
    const char* RoleName() const
    {
        return IsHost() ? "host" : "guest";
    }

    void EndSession()
    {
        LOG_INFO("NETPLAY-SESSION-END simFrames=" << mSimFrames << " ticks=" << mTicks);
        mInSession = false;
        mLockstep.reset();
        mPrevPlayerCount = 0;
        UpdateTitle();
    }

    // In der Sitzung: Eingaben in den Lockstep. Pruefsummen und Desync folgen in Task 9.
    void DrainInSession()
    {
        Netplay::Message m;
        while (mNet->Poll(m))
        {
            if (const auto* in = std::get_if<Netplay::InputMsg>(&m))
            {
                // Auf dem zuverlaessigen, geordneten Kanal ist das immer ein Protokollfehler (task-4-review).
                if (!mLockstep->OnRemote(in->frame, in->pad))
                {
                    LOG_ERROR("NETPLAY: Eingabe fuer Frame " << in->frame << " passt nicht (aktuell " << mLockstep->Current() << ")");
                    mNet->Close(0);
                    Fail(kTextInvalid);
                }
            }
            else if (std::holds_alternative<Netplay::StartSession>(m))
            {
                // Der Host beginnt erst nach dem Sitzungsende eine neue Sitzung.
                LOG_ERROR("NETPLAY: StartSession mitten in der Sitzung");
                mNet->Close(0);
                Fail(kTextInvalid);
            }
        }
    }

    // Ausserhalb der Sitzung: der Gast haelt ein StartSession fest und laesst alles
    // Weitere (Eingaben der neuen Sitzung) in der Warteschlange der NetSession.
    void DrainOutsideSession()
    {
        Netplay::Message m;
        while (!mPendingStart && mNet->Poll(m))
        {
            if (const auto* s = std::get_if<Netplay::StartSession>(&m))
            {
                if (!IsHost())
                {
                    mPendingStart = std::make_unique<Netplay::StartSession>(*s);
                }
            }
            // Sonst: Nachzuegler einer beendeten Sitzung.
        }
    }

    template <class Cond>
    void WaitUntil(Cond cond)
    {
        for (;;)
        {
            if (mNet->State() == Netplay::NetState::Closed)
            {
                ConnectionLost();
            }
            if (cond())
            {
                return;
            }
            UpdateTitle();
            SYS_EventsPump_44FF90();
            std::this_thread::sleep_for(kPumpInterval);
        }
    }

    std::string LobbyText() const
    {
        if (Connected())
        {
            return Netplay::LobbyTitleConnected(mNet->PeerAddress());
        }
        if (IsHost())
        {
            return Netplay::LobbyTitleHostWaiting(mNet->BoundPort(), mNet->SessionCode());
        }
        return Netplay::LobbyTitleGuestConnecting(mArgs.host, mArgs.port);
    }

    void UpdateTitle()
    {
        std::string text = LobbyText();
        if (!mTitleNote.empty())
        {
            text += " " + mTitleNote;
        }
        SetTitle(text);
    }

    void SetTitle(const std::string& suffix)
    {
        TWindowHandleType hwnd = Sys_GetWindowHandle_48E930();
        if (!hwnd)
        {
            return; // das Fenster entsteht erst nach CoopNetplayInit
        }
        const std::string title = WindowTitleAO() + " " + suffix;
        if (title != mLastTitle)
        {
            mLastTitle = title;
            // Direkt ueber SDL: Sys_SetWindowText liegt nicht exportiert in AliveLibAE (AliveDllAO linkt sonst doppelt).
#if USE_SDL3
            SDL_SetWindowTitle(hwnd, title.c_str());
#else
            ::SetWindowTextA(hwnd, title.c_str());
#endif
        }
    }

    [[noreturn]] void ConnectionLost()
    {
        std::string reason = mNet->CloseReason();
        if (reason.empty())
        {
            reason = kTextLost;
        }
        Fail(reason);
    }

    // Log, Messagebox ohne -netbatch, Exit 4. ALIVE_FATAL ist hier tabu (Global Constraints).
    [[noreturn]] void Fail(const std::string& reason)
    {
        LOG_ERROR("NETPLAY-ERROR " << reason);
        WriteSummary(kExitConnection);
        if (!mArgs.batch)
        {
            Sys_MessageBox(Sys_GetWindowHandle_48E930(), reason.c_str(), "R.E.L.I.V.E. Netzwerkspiel", MessageBoxType::eError);
        }
        Finish(kExitConnection);
    }

    [[noreturn]] void Finish(int code)
    {
        WriteSummary(code);
        ShutdownNet();
        el::Loggers::flushAll();
        std::exit(code);
    }

    void WriteSummary(int code)
    {
        if (mSummaryWritten)
        {
            return;
        }
        mSummaryWritten = true;
        LOG_INFO(Netplay::SummaryLine(IsHost(), mSimFrames, mTicks, mInputHash.Value(), code));
        el::Loggers::flushAll();
    }

    void ShutdownNet()
    {
        if (mNet)
        {
            mNet->Close(0);
            mNet.reset(); // stellt Bye und ausstehende Eingaben noch zu (hoechstens 1 s)
        }
    }

    Netplay::NetplayArgs mArgs;
    std::unique_ptr<Netplay::NetSession> mNet;
    std::unique_ptr<Netplay::Lockstep> mLockstep;
    std::unique_ptr<Netplay::StartSession> mPendingStart;
    bool mInSession = false;
    u32 mPrevPlayerCount = 0;
    u32 mSimFrames = 0;
    u32 mTicks = 0;
    Netplay::StateHasher mInputHash;
    bool mSummaryWritten = false;
    std::string mTitleNote;
    std::string mLastTitle;
};

// Bewusst nie geloescht: lebt bis exit(), damit kein statischer Destruktor
// waehrend des Beendens am Netzwerk-Thread haengt.
CoopNetplayDriver* sDriver = nullptr;

void OnExit()
{
    if (sDriver)
    {
        sDriver->OnProcessExit();
    }
}

} // namespace

void CoopNetplayInit(const char* cmdLine)
{
    Netplay::NetplayArgs args;
    std::string err;
    if (!Netplay::ParseNetplayArgs(cmdLine, args, err))
    {
        LOG_ERROR("NETPLAY-ERROR " << err);
        el::Loggers::flushAll();
        if (!cmdLine || !std::strstr(cmdLine, "-netbatch"))
        {
            Sys_MessageBox(nullptr, err.c_str(), "R.E.L.I.V.E. Netzwerkspiel", MessageBoxType::eError);
        }
        std::exit(kExitConnection);
    }

    if (args.role == 0)
    {
        return;
    }

    sDriver = new CoopNetplayDriver(args);
    std::atexit(&OnExit);
    sDriver->Start();
    GetGameAutoPlayer().AttachNetplay(sDriver);
}

bool CoopNetplayActive()
{
    return sDriver != nullptr;
}

bool CoopNetplayInSession()
{
    return sDriver && sDriver->InSession();
}

bool CoopNetplaySkipFmv()
{
    return sDriver && sDriver->Args().batch && !sDriver->Args().showFmv;
}

bool CoopNetplayBlocksLoad()
{
    return sDriver != nullptr;
}

void CoopNetplayReportLoadBlocked()
{
    if (sDriver)
    {
        sDriver->ReportLoadBlocked();
    }
}

bool CoopNetplayAutoStartNewGame()
{
    return sDriver && sDriver->Args().batch && !sDriver->InSession() && sDriver->Connected();
}

void CoopNetplayBeginSession(Netplay::MenuStartFields& fields)
{
    if (sDriver)
    {
        sDriver->BeginSession(fields);
    }
}

} // namespace AO
