#include "stdafx_ao.h"
#include "CoopNetplay.hpp"

#include <algorithm>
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
#include "CoopTravel.hpp"
#include "GameAutoPlayer.hpp"
#include "BaseGameObject.hpp"
#include "BaseAliveGameObject.hpp"
#include "DDCheat.hpp"
#include "SwitchStates.hpp"
#include "../AliveLibAE/Math.hpp"
#include "../AliveLibCommon/Sys_common.hpp"
#include "../AliveLibAE/Input.hpp"
#include "../AliveLibCommon/Netplay/BotInput.hpp"
#include "../AliveLibCommon/Netplay/DataHash.hpp"
#include "../AliveLibCommon/Netplay/DesyncReport.hpp"
#include "../AliveLibCommon/Netplay/Handshake.hpp"
#include "../AliveLibCommon/Netplay/SaveTransfer.hpp"
#include "SaveGame.hpp"
#include "../AliveLibCommon/Netplay/Lockstep.hpp"
#include "../AliveLibCommon/Netplay/NetplayInput.hpp"
#include "../AliveLibCommon/Netplay/SessionEnd.hpp"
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
constexpr int kExitDesync = 3;
constexpr int kExitConnection = 4;
constexpr auto kWaitBeforePump = std::chrono::milliseconds(500);
constexpr auto kPumpInterval = std::chrono::milliseconds(10);
// Erlaubte Bits des Bots (AE-Eingabe): Richtungen, Run, Sneak, Hop, DoAction, Throw, Fart/Roll, GameSpeak 1-8, Chant.
// Nicht dabei: ePause, eUnPause_OrConfirm, eBack, eCheatMode und alle Bits ab 23.
constexpr u32 kBotMask = ::InputCommands::eUp | ::InputCommands::eDown | ::InputCommands::eLeft | ::InputCommands::eRight | ::InputCommands::eRun
                       | ::InputCommands::eSneak | ::InputCommands::eHop | ::InputCommands::eDoAction | ::InputCommands::eThrowItem
                       | ::InputCommands::eFartOrRoll | ::InputCommands::eGameSpeak1 | ::InputCommands::eGameSpeak2 | ::InputCommands::eGameSpeak3
                       | ::InputCommands::eGameSpeak4 | ::InputCommands::eGameSpeak5 | ::InputCommands::eGameSpeak6 | ::InputCommands::eGameSpeak7
                       | ::InputCommands::eGameSpeak8 | ::InputCommands::eChant;
static_assert(kBotMask == (1u << 19) - 1, "Bot-Maske: Bits 0..18 der AE-Eingabe");
constexpr const char* kTextLost = "Verbindung zum Mitspieler verloren.";
constexpr const char* kTextInvalid = "Ungueltige Daten vom Mitspieler.";
constexpr const char* kTextNoFinal = "Der Mitspieler hat das Sitzungsende nicht bestaetigt (keine Abschlusspruefsumme nach 60 s).";
constexpr const char* kTextSaveDeclined = "Spielstand abgelehnt, die Verbindung wird beendet.";
constexpr const char* kTextLoadBlocked = "Nur der Host kann laden \xe2\x80\x93 w\xc3\xa4hle \"Begin\", der Spielstand kommt vom Host.";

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

// Ein Durchlauf ueber den Zustand fuer Hash und Dump zugleich (Task 9). Reihenfolge
// wie im Brief: Objektzahl ohne eLoadingFile_39; je Objekt typeId und bei
// eIsBaseAliveGameObject_Bit6 die sieben Felder aus Recorder::SaveObjectStates;
// getoetete/gerettete Mudokons; Schalter; fuenf RNG-Indizes; gnFrameCount.
// Kein Zeigerwert geht ein (Global Constraints).
void WalkState(Netplay::StateHasher* hash, std::string* text)
{
    char line[256];
    auto put = [&](int n) {
        if (text && n > 0)
        {
            text->append(line, std::min(static_cast<size_t>(n), sizeof(line) - 1));
        }
    };

    u32 count = 0;
    for (s32 i = 0; i < gBaseGameObject_list_9F2DF0->Size(); i++)
    {
        if (gBaseGameObject_list_9F2DF0->ItemAt(i)->field_4_typeId != Types::eLoadingFile_39)
        {
            ++count;
        }
    }
    if (hash)
    {
        hash->AddU32(count);
    }
    put(std::snprintf(line, sizeof(line), "objects=%u\n", count));

    u32 idx = 0;
    for (s32 i = 0; i < gBaseGameObject_list_9F2DF0->Size(); i++)
    {
        BaseGameObject* pObj = gBaseGameObject_list_9F2DF0->ItemAt(i);
        if (pObj->field_4_typeId == Types::eLoadingFile_39)
        {
            continue;
        }

        const s16 type = static_cast<s16>(pObj->field_4_typeId);
        if (hash)
        {
            hash->AddU16(static_cast<u16>(type));
        }

        if (pObj->field_6_flags.Get(BaseGameObject::eIsBaseAliveGameObject_Bit6))
        {
            auto pAlive = static_cast<BaseAliveGameObject*>(pObj);
            if (hash)
            {
                hash->AddU32(static_cast<u32>(pAlive->field_A8_xpos.fpValue));
                hash->AddU32(static_cast<u32>(pAlive->field_AC_ypos.fpValue));
                hash->AddU32(static_cast<u32>(pAlive->field_E8_LastLineYPos.fpValue));
                hash->AddU16(static_cast<u16>(pAlive->field_FC_current_motion));
                hash->AddU16(static_cast<u16>(pAlive->field_FE_next_motion));
                hash->AddU16(static_cast<u16>(pAlive->field_E4_previous_motion));
                hash->AddU32(static_cast<u32>(pAlive->field_100_health.fpValue));
            }
            put(std::snprintf(line, sizeof(line), "%u type=%d x=%d y=%d lastLineY=%d motion=%d next=%d prev=%d health=%d\n",
                              idx, type, pAlive->field_A8_xpos.fpValue, pAlive->field_AC_ypos.fpValue, pAlive->field_E8_LastLineYPos.fpValue,
                              pAlive->field_FC_current_motion, pAlive->field_FE_next_motion, pAlive->field_E4_previous_motion,
                              pAlive->field_100_health.fpValue));
        }
        else
        {
            put(std::snprintf(line, sizeof(line), "%u type=%d\n", idx, type));
        }
        ++idx;
    }

    if (hash)
    {
        hash->AddU16(static_cast<u16>(sKilledMudokons_5076BC));
        hash->AddU16(static_cast<u16>(sRescuedMudokons_5076C0));
        hash->AddBytes(sSwitchStates_505568.mData, sizeof(sSwitchStates_505568.mData));
    }
    put(std::snprintf(line, sizeof(line), "killedMuds=%d rescuedMuds=%d\n", sKilledMudokons_5076BC, sRescuedMudokons_5076C0));

    // Schalter zu 32 je Zeile, damit fc die Stelle zeigt
    constexpr size_t kPerLine = 32;
    for (size_t row = 0; row < sizeof(sSwitchStates_505568.mData); row += kPerLine)
    {
        put(std::snprintf(line, sizeof(line), "switches[%3u]=", static_cast<u32>(row)));
        for (size_t k = 0; k < kPerLine; ++k)
        {
            put(std::snprintf(line, sizeof(line), "%02x", static_cast<u8>(sSwitchStates_505568.mData[row + k])));
        }
        put(std::snprintf(line, sizeof(line), "\n"));
    }

    const u8 rng[5] = {AE_GetRndSeed(), sHintFlyRndSeed_4C6AA4, sLeafRandIdx_4D148C, sSlogRndSeed_9F11C4, sWellRndSeed_4D1488};
    if (hash)
    {
        for (const u8 r : rng)
        {
            hash->AddU8(r);
        }
        hash->AddU32(gnFrameCount_507670);
    }
    put(std::snprintf(line, sizeof(line), "rng=%u,%u,%u,%u,%u frameCount=%u\n", rng[0], rng[1], rng[2], rng[3], rng[4], gnFrameCount_507670));
}

// Spielstand der Gegenstelle: Groesse, Pruefsumme und Startkarte wie beim eigenen Laden.
bool ValidSave(const std::vector<u8>& bytes)
{
    static_assert(sizeof(SaveData) == Netplay::kSaveSize, "SaveTransfer passt nicht zu SaveData");
    if (bytes.size() != sizeof(SaveData))
    {
        return false;
    }
    auto pSave = std::make_unique<SaveData>();
    std::memcpy(pSave.get(), bytes.data(), sizeof(SaveData));
    Netplay::StartSession s{};
    s.startInMap = 1;
    s.level = static_cast<u16>(pSave->field_212_saved_level);
    s.path = static_cast<u16>(pSave->field_214_saved_path);
    s.camera = static_cast<u16>(pSave->field_216_saved_camera);
    return SaveGame::Hash(pSave.get()) == pSave->field_200_hashValue && ValidStartMap(s);
}

// Ja/Nein mit "Nein" als Vorauswahl (Sys_MessageBox waehlt "Ja" vor). Nein, Schliessen und Fehler lehnen ab.
bool AskTrustSave()
{
#ifdef _WIN32
    return ::MessageBoxW(nullptr,
                         L"Der Host will einen Spielstand laden und schickt ihn an deinen PC.\n\n"
                         L"Ein manipulierter Spielstand kann deinem PC schaden. Stimme nur zu, "
                         L"wenn du den Host kennst und ihm vertraust.\n\nSpielstand annehmen?",
                         L"R.E.L.I.V.E. Netzwerkspiel",
                         MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING | MB_TOPMOST | MB_SETFOREGROUND)
        == IDYES;
#else
    return false;
#endif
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
                                      << " checksum=" << mArgs.checksumInterval << " batch=" << (mArgs.batch ? 1 : 0) << " exitAfter=" << mArgs.exitAfter << " coopFree=" << (mArgs.freeRoam ? 1 : 0));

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

    bool FreeRoam() const
    {
        return mFreeRoam;
    }

    bool Tick(u32 localPad, u32 out[2]) override
    {
        // Genau einmal je Takt einplanen und senden, nie in der Warteschleife (task-7-review).
        if (mBot)
        {
            localPad = BotPad(mLockstep->Current() + mDelay);
        }
        if (mArgs.botAnswer != 0)
        {
            // COOP: -netbot_answer (Task 11): Antwort 60 Takte nach Erscheinen der Frage, gelesen aus dem
            // Simulationszustand; geht wie jede Eingabe durch den Lockstep.
            mBotAskedTicks = CoopTravelPromptAsks(CoopNetplayLocalSlot()) ? mBotAskedTicks + 1 : 0;
            const u32 answer = BotAnswerBits(mBotAskedTicks, mArgs.botAnswer);
            if (answer != 0)
            {
                LOG_INFO("NETPLAY-BOT-ANSWER " << (answer == kCoopYes ? "yes" : "no") << " tick=" << mTicks);
            }
            localPad |= answer;
        }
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
            // simFrame zaehlt OnFrameEnd, nicht Takte (task-7-review): Pausentakte enden ohne Frame-Ende.
            const u32 f = mSessionFrame;
            // Quit ins Menue: beide Seiten sehen den Abfall am selben Frame, weil er aus
            // denselben Eingaben folgt. Die Verbindung bleibt offen.
            const u32 count = static_cast<u32>(Coop().mPlayers.Count());
            const bool ending = mPrevPlayerCount > 0 && count == 0;

            if (ending && mArgs.debugStallFinalSec != 0)
            {
                // Test fuer das Zeitlimit des Hosts: Fenster und Netzwerk-Thread laufen weiter, wie bei etwas Modalem.
                LOG_WARNING("NETPLAY-DEBUG haengt " << mArgs.debugStallFinalSec << " s vor der Abschlusspruefsumme");
                const Clock::time_point stallStart = Clock::now();
                while (MsSince(stallStart) < static_cast<u64>(mArgs.debugStallFinalSec) * 1000u)
                {
                    SYS_EventsPump_44FF90();
                    std::this_thread::sleep_for(kPumpInterval);
                }
            }

            // Am Sitzungsende zusaetzlich eine Abschlusspruefsumme, falls f kein regulaerer Pruefframe ist.
            if (Netplay::IsChecksumFrame(f, mChecksumInterval) || (ending && Netplay::NeedsFinalChecksum(f, mChecksumInterval)))
            {
                Netplay::StateHasher h;
                std::string dump;
                WalkState(&h, &dump);
                LOG_INFO(Netplay::ChecksumLine(f, h.Value()));
                mHistory.Local(f, h.Value(), std::move(dump));
                mLedger.Local(f, h.Value());
                mNet->Send(Netplay::ChecksumMsg{f, h.Value(), 0});
                CheckLedger();
            }

            // Nach dem Hash: der eingeschleuste Fehler zeigt sich ab der naechsten Pruefsumme.
            if (mArgs.debugDesyncAt != 0 && f == mArgs.debugDesyncAt)
            {
                AE_SetRndSeed(static_cast<u8>(AE_GetRndSeed() + 1));
                LOG_WARNING("NETPLAY-DEBUG sRandomSeed um 1 erhoeht an simFrame=" << f);
            }

            ++mSessionFrame;
            ++mSimFrames;

            if (ending)
            {
                EndSession(f);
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

    void SetSaveToLoad(const void* data, size_t len)
    {
        const u8* bytes = static_cast<const u8*>(data);
        mSaveToLoad.assign(bytes, bytes + len);
    }

    // Gast: der Host hat schon eine Sitzung mit Spielstand begonnen, also ohne Tastendruck "Neues Spiel".
    bool HostLoadsSave() const
    {
        return !IsHost() && !mInSession && mPendingStart && mPendingStart->loadSave != 0;
    }

    void BeginSession(Netplay::MenuStartFields& fields, std::vector<u8>& save)
    {
        Netplay::StartSession s{};
        if (IsHost())
        {
            // Nach einem Sitzungsende zuerst die Abschlusspruefsumme des Gastes abwarten (M1): Danach
            // sendet er nichts mehr aus der alten Sitzung, StartSession trifft ihn nicht mitten darin.
            // Dabei werden Nachzuegler (Desync, Pruefsummen, weiterlaufende Eingaben) ausgewertet.
            // Mit Zeitlimit (Task-10-Review Minor 2): ein Gast in etwas Modalem haelt die Verbindung am Leben.
            const Clock::time_point waitStart = Clock::now();
            bool waitLogged = false;
            WaitUntil([&] {
                DrainOutsideSession();
                const bool finalSeen = mEnded && mHistory.RemoteHash(mEndFrame).has_value();
                if (Connected() && Netplay::HostMayStart(mEnded, finalSeen))
                {
                    if (waitLogged)
                    {
                        LOG_INFO("NETPLAY-WAIT-FINAL done ms=" << MsSince(waitStart));
                    }
                    return true;
                }
                if (mEnded && !finalSeen)
                {
                    if (!waitLogged)
                    {
                        waitLogged = true;
                        LOG_INFO("NETPLAY-WAIT-FINAL Warte auf die Abschlusspruefsumme des Gastes, endFrame=" << mEndFrame);
                        mTitleNote = Netplay::kTitleWaitingForPartner;
                    }
                    if (Netplay::FinalChecksumOverdue(MsSince(waitStart), Netplay::kFinalChecksumTimeoutMs))
                    {
                        LOG_ERROR("NETPLAY: keine Abschlusspruefsumme fuer simFrame=" << mEndFrame << " nach " << Netplay::kFinalChecksumTimeoutMs / 1000 << " s");
                        mNet->Close(0);
                        Fail(kTextNoFinal);
                    }
                }
                return false;
            });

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
            s.freeRoam = mArgs.freeRoam ? 1 : 0;
            save = std::move(mSaveToLoad);
            mSaveToLoad.clear();
            s.loadSave = save.empty() ? 0 : 1;
            if (s.loadSave)
            {
                for (const auto& chunk : Netplay::SplitSave(save.data(), save.size()))
                {
                    mNet->Send(chunk);
                }
            }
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

            save.clear();
            if (s.loadSave)
            {
                if (!mAssembler.Complete() || !ValidSave(mAssembler.Data()))
                {
                    LOG_ERROR("NETPLAY: Spielstand vom Host unvollstaendig oder ungueltig");
                    mNet->Close(0);
                    Fail(kTextInvalid);
                }
                // Die Pruefung oben deckt nicht jeden Wert des Spielstands ab: nur von einem Host annehmen,
                // dem der Spieler vertraut. -netbatch (Testlaeufe) fragt nicht.
                if (!mArgs.batch && !AskTrustSave())
                {
                    Fail(kTextSaveDeclined);
                }
                save = mAssembler.Data();
            }
            mAssembler.Clear();

            if ((s.freeRoam != 0) != mArgs.freeRoam)
            {
                // COOP: Abschluss-Review D (Minor) - neutral: auch ohne eigenen Schalter, wenn der Host -coop_leash hat.
                LOG_WARNING("NETPLAY: Modus (frei/-coop_leash) weicht vom Host ab, es gilt der Host: coopFree=" << static_cast<u32>(s.freeRoam));
            }
        }

        LOG_INFO(Netplay::StartSessionLine(IsHost(), s));
        mFreeRoam = s.freeRoam != 0;

        mLockstep = std::make_unique<Netplay::Lockstep>(IsHost() ? 0u : 1u, s.inputDelay);
        if (mArgs.botSeed != 0)
        {
            mBot = std::make_unique<Netplay::BotInput>(mArgs.botSeed, kBotMask);
        }
        // Je Sitzung neu (task-5-review); NetSession trennt die Nachrichten nach Sitzungsnummer.
        mLedger = Netplay::ChecksumLedger{};
        mHistory = Netplay::ChecksumHistory{};
        mChecksumInterval = s.checksumInterval;
        mDelay = s.inputDelay < 1 ? 1u : (s.inputDelay > 10 ? 10u : s.inputDelay); // wie in Lockstep begrenzt
        mSessionFrame = 0;
        ++mSessionNumber;
        mInSession = true;
        mEnded = false;
        mPrevPlayerCount = 0;
        mTitleNote.clear();
        UpdateTitle();
    }

    void PauseEvent(bool open, s32 slot)
    {
        if (mInSession && mLockstep)
        {
            const u32 cur = mLockstep->Current();
            LOG_INFO("NETPLAY-PAUSE " << (open ? "open" : "close") << " slot=" << slot << " tick=" << (cur > 0 ? cur - 1 : 0));
        }
    }

    bool BotMenuLoadPending() const
    {
        return mArgs.botMenuLoad && !mLoadBlockedSeen && !mInSession && Connected();
    }

    void ReportLoadBlocked()
    {
        mLoadBlockedSeen = true;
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

    // -netbot: Zufallseingabe statt des lokalen Geraets. frame ist der Lockstep-Frame, in dem das Pad
    // wirkt. -netbot_pause_at/-netbot_quit_at: feste Folgen aus BotScriptPad; Quit nur in der ersten
    // Sitzung, damit die zweite (nach -netbatch neu gestartet) bis -netexit_after laeuft.
    u32 BotPad(u32 frame)
    {
        u32 pad = mBot->Next(); // je Takt genau einmal, auch wenn die Folge den Wert ersetzt
        const Netplay::BotKeys keys{::InputCommands::Enum::ePause, ::InputCommands::Enum::eUnPause_OrConfirm, ::InputCommands::Enum::eUp};
        Netplay::BotScriptPad(frame, mArgs.botPauseAt, mSessionNumber == 1 ? mArgs.botQuitAt : 0u, keys, pad);
        return pad;
    }

    void EndSession(u32 endFrame)
    {
        LOG_INFO("NETPLAY-SESSION-END session=" << mSessionNumber << " simFrames=" << mSimFrames << " ticks=" << mTicks << " endFrame=" << endFrame << " ledgerPending=" << mLedger.Pending());
        mInSession = false;
        mEnded = true;
        mEndFrame = endFrame;
        mLastScheduled = Netplay::LastScheduledFrame(mLockstep->Current(), mDelay);
        mLockstep.reset();
        mPrevPlayerCount = 0;
        UpdateTitle();
    }

    void CheckLedger()
    {
        if (const auto bad = mLedger.FirstMismatch())
        {
            Desync(*bad, true);
        }
    }

    // Desync-Bericht: DesyncMsg (nur wenn hier erkannt), Datei, Logzeile,
    // Messagebox ohne -netbatch, Exit 3. Keine Fatal-Box der Engine (Global Constraints).
    [[noreturn]] void Desync(u32 simFrame, bool detectedHere)
    {
        if (detectedHere)
        {
            mNet->Send(Netplay::DesyncMsg{simFrame, 0});
        }

        const std::string file = Netplay::DesyncFileName(IsHost(), simFrame);
        const std::string* stored = mHistory.LocalDump(simFrame);
        std::string text = Netplay::DesyncHeader(IsHost(), simFrame, mHistory.LocalHash(simFrame), mHistory.RemoteHash(simFrame), mSessionFrame, stored != nullptr);
        if (stored)
        {
            text += *stored;
        }
        else
        {
            WalkState(nullptr, &text);
        }

        if (FILE* fp = std::fopen(file.c_str(), "wb"))
        {
            std::fwrite(text.data(), 1, text.size(), fp);
            std::fclose(fp);
        }
        else
        {
            LOG_ERROR("NETPLAY: " << file << " nicht schreibbar");
        }

        LOG_ERROR(Netplay::DesyncLine(simFrame));
        LOG_ERROR("NETPLAY: Desync " << (detectedHere ? "hier erkannt" : "vom Mitspieler gemeldet") << ", Bericht " << file);
        WriteSummary(kExitDesync);
        if (!mArgs.batch)
        {
            const std::string box = Netplay::DesyncBoxText(simFrame, file);
            Sys_MessageBox(Sys_GetWindowHandle_48E930(), box.c_str(), "R.E.L.I.V.E. Netzwerkspiel", MessageBoxType::eError);
        }
        Finish(kExitDesync);
    }

    // In der Sitzung: Eingaben in den Lockstep, Pruefsummen ins Ledger, Desync-Meldungen.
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
            else if (const auto* cs = std::get_if<Netplay::ChecksumMsg>(&m))
            {
                mHistory.Remote(cs->simFrame, cs->hash);
                mLedger.Remote(cs->simFrame, cs->hash);
                CheckLedger();
            }
            else if (const auto* ds = std::get_if<Netplay::DesyncMsg>(&m))
            {
                Desync(ds->simFrame, false);
            }
            else if (std::holds_alternative<Netplay::SaveChunk>(m))
            {
                LOG_ERROR("NETPLAY: Spielstand mitten in der Sitzung");
                mNet->Close(0);
                Fail(kTextInvalid);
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
    // Nachzuegler einer beendeten Sitzung (bis zum naechsten StartSession tragen sie noch deren
    // Sitzungsnummer) gehen nicht verloren: Desync und Pruefsummen wirken weiter (task-9-review Important 1).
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
            else if (const auto* chunk = std::get_if<Netplay::SaveChunk>(&m))
            {
                if (!mAssembler.Add(*chunk))
                {
                    mNet->Close(0);
                    Fail(kTextInvalid);
                }
            }
            else if (!mEnded)
            {
                // Vor der ersten Sitzung gibt es nichts zu vergleichen.
            }
            else if (const auto* cs = std::get_if<Netplay::ChecksumMsg>(&m))
            {
                mHistory.Remote(cs->simFrame, cs->hash);
                mLedger.Remote(cs->simFrame, cs->hash);
                CheckLedger();
            }
            else if (const auto* ds = std::get_if<Netplay::DesyncMsg>(&m))
            {
                Desync(ds->simFrame, false);
            }
            else if (const auto* in = std::get_if<Netplay::InputMsg>(&m))
            {
                // Der Partner hat die Sitzung nicht am selben Frame beendet. Ohne Meldung
                // wartete er in Tick auf unsere Eingaben, bis die Verbindung faellt.
                if (Netplay::PartnerRanOn(in->frame, mLastScheduled))
                {
                    LOG_ERROR("NETPLAY: Partner spielt nach dem Sitzungsende weiter (Eingabe fuer Frame " << in->frame << ", unser letzter " << mLastScheduled << ")");
                    Desync(mEndFrame, true);
                }
            }
        }
    }

    template <class Cond>
    void WaitUntil(Cond cond)
    {
        for (;;)
        {
            // Zuerst leeren (in cond), dann den Zustand pruefen: eine abweichende Abschlusspruefsumme eines Gastes,
            // der gleich danach trennt, ergibt dann Exit 3 statt Exit 4 (Task-10-Review Minor 2).
            if (cond())
            {
                return;
            }
            if (mNet->State() == Netplay::NetState::Closed)
            {
                ConnectionLost();
            }
            UpdateTitle();
            SYS_EventsPump_44FF90();
            std::this_thread::sleep_for(kPumpInterval);
        }
    }

    static u64 MsSince(Clock::time_point t)
    {
        return static_cast<u64>(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - t).count());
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

    // Log, Messagebox ohne -netbatch, Exit 4. Die Fatal-Box der Engine ist hier tabu (Global Constraints).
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
    std::unique_ptr<Netplay::BotInput> mBot;
    std::unique_ptr<Netplay::StartSession> mPendingStart;
    std::vector<u8> mSaveToLoad;      // Host: im Menue gewaehlt, noch nicht gestartet
    Netplay::SaveAssembler mAssembler; // Gast: Spielstand des Hosts
    bool mInSession = false;
    bool mFreeRoam = false; // aus StartSession, auf beiden Seiten gleich
    bool mEnded = false;       // eine Sitzung ist beendet, die naechste noch nicht gestartet
    u32 mEndFrame = 0;         // letzter simFrame der beendeten Sitzung
    u32 mDelay = 1;            // Eingabeverzoegerung der laufenden Sitzung
    u32 mLastScheduled = 0;    // letzter von uns eingeplanter Lockstep-Frame dieser Sitzung
    u32 mPrevPlayerCount = 0;
    u32 mSimFrames = 0;    // ueber alle Sitzungen (NETPLAY-SUMMARY, -netexit_after)
    u32 mSessionFrame = 0; // simFrame der laufenden Sitzung, ab 0 (Pruefsummen)
    u32 mSessionNumber = 0; // 1 = erste Sitzung
    u32 mChecksumInterval = 0;
    Netplay::ChecksumLedger mLedger;
    Netplay::ChecksumHistory mHistory;
    u32 mTicks = 0;
    Netplay::StateHasher mInputHash;
    bool mSummaryWritten = false;
    bool mLoadBlockedSeen = false; // Ladeschutz hat einmal gegriffen (-netbot_menu_load)
    u32 mBotAskedTicks = 0;        // -netbot_answer: Takte, die die Frage an den lokalen Slot offen ist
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

u64 CoopStateHash()
{
    Netplay::StateHasher h;
    WalkState(&h, nullptr);
    return h.Value();
}

void CoopWriteStateDump(FILE* fp)
{
    if (!fp)
    {
        return;
    }
    std::string text;
    WalkState(nullptr, &text);
    std::fwrite(text.data(), 1, text.size(), fp);
}

void CoopNetplayPauseEvent(bool open, s32 slot)
{
    if (sDriver)
    {
        sDriver->PauseEvent(open, slot);
    }
}

bool CoopNetplayActive()
{
    return sDriver != nullptr;
}

bool CoopNetplayInSession()
{
    return sDriver && sDriver->InSession();
}

bool CoopNetplayFreeRoam()
{
    return CoopNetplayInSession() && sDriver->FreeRoam();
}

u32 CoopNetplayLocalSlot()
{
    return (sDriver && sDriver->Args().role == 2) ? 1u : 0u;
}

void CoopNetplayAnswer(u32 slot, bool& yes, bool& no)
{
    yes = false;
    no = false;
    if (!CoopNetplayInSession() || slot > 1)
    {
        return;
    }
    // Im Netzwerkspiel ist Pad s der Slot s (Host 0, Gast 1); field_C_held = in diesem Takt neu gedrueckt.
    const u32 pressedNow = ::Input().field_0_pads[slot].field_C_held;
    yes = (pressedNow & kCoopYes) != 0;
    no = (pressedNow & kCoopNo) != 0;
}

bool CoopNetplaySkipFmv()
{
    return sDriver && sDriver->Args().batch && !sDriver->Args().showFmv;
}

bool CoopNetplayBlocksLoad()
{
    return sDriver != nullptr && !sDriver->IsHost();
}

void CoopNetplaySetSaveToLoad(const void* data, size_t len)
{
    if (sDriver)
    {
        sDriver->SetSaveToLoad(data, len);
    }
}

void CoopNetplayReportLoadBlocked()
{
    if (sDriver)
    {
        sDriver->ReportLoadBlocked();
    }
}

bool CoopNetplayBotMenuLoad()
{
    return sDriver && sDriver->BotMenuLoadPending();
}

bool CoopNetplayAutoStartNewGame()
{
    // COOP: auch beim Gast, sobald der Host einen Spielstand geladen hat (er muss nichts druecken).
    return sDriver && (sDriver->HostLoadsSave() || (sDriver->Args().batch && !sDriver->InSession() && sDriver->Connected()));
}

void CoopNetplayBeginSession(Netplay::MenuStartFields& fields, std::vector<u8>& save)
{
    if (sDriver)
    {
        sDriver->BeginSession(fields, save);
    }
}

} // namespace AO
