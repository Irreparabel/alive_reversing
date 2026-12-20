#pragma once

#include <cstdio>
#include <string>
#include <vector>

#include "../Types.hpp"
#include "Protocol.hpp"

// COOP: Kommandozeile, Sitzungsstart und Lobby-Texte des Netzwerk-Coops.
// Header-only und engine-frei, damit netplay_unit_test sie ohne Engine prueft.
namespace Netplay {

struct NetplayArgs
{
    u8 role = 0; // 0 = aus, 1 = Host, 2 = Gast
    std::string host;
    u16 port = 7777;
    u8 delay = 3;
    u16 checksumInterval = 30;
    bool batch = false;
    bool freeRoam = true; // COOP: freies Bewegen innerhalb eines Pfads, Standard; -coop_leash schaltet auf eine gemeinsame Kamera (-coop_free bleibt erlaubt)
    bool showFmv = false;
    bool botMenuLoad = false; // -netbot_menu_load: Test des Ladeschutzes (Task 8, Handtest 6c)  // -netfmv: FMVs auch mit -netbatch abspielen (Testlauf "eine Seite blockiert lange")
    u32 exitAfter = 0;
    u32 botSeed = 0;       // Task 10
    u32 botPauseAt = 0;    // Task 10
    u32 botQuitAt = 0;     // nur erste Sitzung: Quit ueber das Pausemenue (Task-10-Review Minor 1)
    u8 botAnswer = 0;      // COOP: -netbot_answer=yes|no (frei im Abschnitt, Task 11): 0 aus, 1 Ja, 2 Nein
    u32 debugDesyncAt = 0; // Task 9
    u32 debugStallFinalSec = 0; // Test: am Sitzungsende so lange vor der Abschlusspruefsumme haengen
    std::string code;      // Gast: Sitzungscode des Hosts (Task 6b)
};

namespace Detail {

inline std::vector<std::string> SplitArgs(const char* cmdLine)
{
    std::vector<std::string> out;
    if (!cmdLine)
    {
        return out;
    }

    std::string cur;
    for (const char* p = cmdLine; *p; ++p)
    {
        if (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
        {
            if (!cur.empty())
            {
                out.push_back(cur);
                cur.clear();
            }
        }
        else
        {
            cur += *p;
        }
    }
    if (!cur.empty())
    {
        out.push_back(cur);
    }
    return out;
}

// Nur Dezimalziffern, nicht leer, hoechstens max.
inline bool ParseUnsigned(const std::string& s, u32 max, u32& out)
{
    if (s.empty() || s.size() > 10)
    {
        return false;
    }

    u64 v = 0;
    for (const char c : s)
    {
        if (c < '0' || c > '9')
        {
            return false;
        }
        v = v * 10 + static_cast<u64>(c - '0');
    }

    if (v > max)
    {
        return false;
    }
    out = static_cast<u32>(v);
    return true;
}

inline bool StartsWith(const std::string& s, const char* prefix, std::string& rest)
{
    const std::string p(prefix);
    if (s.compare(0, p.size(), p) != 0)
    {
        return false;
    }
    rest = s.substr(p.size());
    return true;
}

inline bool ParsePort(const std::string& s, u16& out)
{
    u32 v = 0;
    if (!ParseUnsigned(s, 65535, v) || v == 0)
    {
        return false;
    }
    out = static_cast<u16>(v);
    return true;
}

} // namespace Detail

// Liest -host=PORT, -join=IP:PORT, -code=, -netdelay=, -netchecksum=, -netbatch, -netfmv,
// -netexit_after=, -netbot=, -netbot_pause_at=, -netbot_quit_at=, -netdebug_desync_at=,
// -netdebug_stall_final=, -netbot_menu_load, -netbot_answer=, -coop_free, -coop_leash.
// Andere Schalter bleiben unbeachtet. false mit deutschem Text in err bei Fehlern;
// out ist dann unbestimmt.
inline bool ParseNetplayArgs(const char* cmdLine, NetplayArgs& out, std::string& err)
{
    out = NetplayArgs{};
    err.clear();

    bool sawHost = false;
    bool sawJoin = false;
    bool sawNetOption = false;
    bool sawRecordOrPlay = false;
    bool sawFree = false;
    bool sawLeash = false;

    for (const std::string& arg : Detail::SplitArgs(cmdLine))
    {
        std::string v;
        u32 n = 0;
        if (Detail::StartsWith(arg, "-host=", v))
        {
            sawHost = true;
            if (!Detail::ParsePort(v, out.port))
            {
                err = "-host erwartet einen Port zwischen 1 und 65535.";
                return false;
            }
        }
        else if (Detail::StartsWith(arg, "-join=", v))
        {
            sawJoin = true;
            const size_t colon = v.rfind(':');
            if (colon == std::string::npos || colon == 0 || !Detail::ParsePort(v.substr(colon + 1), out.port))
            {
                err = "-join erwartet IP:PORT, zum Beispiel -join=192.168.0.10:7777.";
                return false;
            }
            out.host = v.substr(0, colon);
        }
        else if (Detail::StartsWith(arg, "-code=", v))
        {
            out.code = v;
        }
        else if (Detail::StartsWith(arg, "-netdelay=", v))
        {
            sawNetOption = true;
            if (!Detail::ParseUnsigned(v, 10, n) || n < 1)
            {
                err = "netdelay muss zwischen 1 und 10 liegen";
                return false;
            }
            out.delay = static_cast<u8>(n);
        }
        else if (Detail::StartsWith(arg, "-netchecksum=", v))
        {
            sawNetOption = true;
            if (!Detail::ParseUnsigned(v, 65535, n) || n < 1)
            {
                err = "netchecksum muss zwischen 1 und 65535 liegen";
                return false;
            }
            out.checksumInterval = static_cast<u16>(n);
        }
        else if (arg == "-netbatch")
        {
            sawNetOption = true;
            out.batch = true;
        }
        else if (arg == "-coop_free")
        {
            sawNetOption = true;
            sawFree = true;
            out.freeRoam = true;
        }
        else if (arg == "-coop_leash")
        {
            sawNetOption = true;
            sawLeash = true;
            out.freeRoam = false;
        }
        else if (arg == "-netbot_menu_load")
        {
            sawNetOption = true;
            out.botMenuLoad = true;
        }
        else if (arg == "-netfmv")
        {
            sawNetOption = true;
            out.showFmv = true;
        }
        else if (Detail::StartsWith(arg, "-netexit_after=", v))
        {
            sawNetOption = true;
            if (!Detail::ParseUnsigned(v, 0xFFFFFFFFu, out.exitAfter))
            {
                err = "netexit_after erwartet eine Zahl.";
                return false;
            }
        }
        else if (Detail::StartsWith(arg, "-netbot=", v))
        {
            sawNetOption = true;
            if (!Detail::ParseUnsigned(v, 0xFFFFFFFFu, out.botSeed))
            {
                err = "netbot erwartet eine Zahl.";
                return false;
            }
        }
        else if (Detail::StartsWith(arg, "-netbot_pause_at=", v))
        {
            sawNetOption = true;
            if (!Detail::ParseUnsigned(v, 0xFFFFFFFFu, out.botPauseAt))
            {
                err = "netbot_pause_at erwartet eine Zahl.";
                return false;
            }
        }
        else if (Detail::StartsWith(arg, "-netbot_quit_at=", v))
        {
            sawNetOption = true;
            if (!Detail::ParseUnsigned(v, 0xFFFFFFFFu, out.botQuitAt))
            {
                err = "netbot_quit_at erwartet eine Zahl.";
                return false;
            }
        }
        else if (Detail::StartsWith(arg, "-netbot_answer=", v))
        {
            sawNetOption = true;
            if (v == "yes")
            {
                out.botAnswer = 1;
            }
            else if (v == "no")
            {
                out.botAnswer = 2;
            }
            else
            {
                err = "netbot_answer erwartet yes oder no.";
                return false;
            }
        }
        else if (Detail::StartsWith(arg, "-netdebug_desync_at=", v))
        {
            sawNetOption = true;
            if (!Detail::ParseUnsigned(v, 0xFFFFFFFFu, out.debugDesyncAt))
            {
                err = "netdebug_desync_at erwartet eine Zahl.";
                return false;
            }
        }
        else if (Detail::StartsWith(arg, "-netdebug_stall_final=", v))
        {
            sawNetOption = true;
            if (!Detail::ParseUnsigned(v, 600, out.debugStallFinalSec))
            {
                err = "netdebug_stall_final erwartet Sekunden (0 bis 600).";
                return false;
            }
        }
        else if (Detail::StartsWith(arg, "-record=", v) || Detail::StartsWith(arg, "-play=", v))
        {
            sawRecordOrPlay = true;
        }
    }

    if (sawHost && sawJoin)
    {
        err = "-host und -join schliessen sich aus.";
        return false;
    }

    if (sawFree && sawLeash)
    {
        err = "-coop_free und -coop_leash schliessen sich aus.";
        return false;
    }

    if (!sawHost && !sawJoin)
    {
        if (sawNetOption)
        {
            err = "Netzwerk-Schalter ohne -host= oder -join=.";
            return false;
        }
        out.role = 0;
        return true;
    }

    if (sawRecordOrPlay)
    {
        err = "-host/-join gehen nicht zusammen mit -record/-play.";
        return false;
    }

    if (sawJoin && out.code.empty())
    {
        err = "-join braucht den Sitzungscode des Hosts: -code=XXXXXXXX.";
        return false;
    }

    out.role = sawHost ? 1 : 2;
    return true;
}

// Startparameter des Menues (Menu::field_20C_bStartInSpecificMap und :2156-2159).
struct MenuStartFields
{
    bool startInMap;
    u16 level, path, camera;
    s16 xpos, ypos;
};

// Der Gast uebernimmt alle Felder des Hosts. Ohne startInMap des Hosts wird auch
// die eigene Level-Select-Wahl verworfen (startInMap geloescht).
inline void ApplyStartSession(const StartSession& s, MenuStartFields& f)
{
    f.startInMap = s.startInMap != 0;
    f.level = s.level;
    f.path = s.path;
    f.camera = s.camera;
    f.xpos = s.xpos;
    f.ypos = s.ypos;
}

// Lobby im Fenstertitel (UTF-8).
constexpr const char* kTitleWaitingForPartner = "Warte auf Mitspieler \xe2\x80\xa6";

inline std::string LobbyTitleHostWaiting(u16 port, const std::string& code)
{
    return "[Host :" + std::to_string(port) + " \xe2\x80\x93 warte auf Mitspieler] Code: " + code;
}

inline std::string LobbyTitleConnected(const std::string& ip)
{
    return "[Verbunden mit " + ip + "]";
}

inline std::string LobbyTitleGuestConnecting(const std::string& host, u16 port)
{
    return "[Gast \xe2\x80\x93 verbinde mit " + host + ":" + std::to_string(port) + "]";
}

// Die Zeile, die Scripts/netplay_localhost.ps1 auswertet.
inline std::string SummaryLine(bool isHost, u32 simFrames, u32 ticks, u64 inputHash, int exitCode)
{
    char hex[17] = {};
    std::snprintf(hex, sizeof(hex), "%016llx", static_cast<unsigned long long>(inputHash));
    return std::string("NETPLAY-SUMMARY role=") + (isHost ? "host" : "guest") + " simFrames=" + std::to_string(simFrames) + " ticks=" + std::to_string(ticks) + " inputHash=" + hex + " exit=" + std::to_string(exitCode);
}

// Alle Werte des StartSession als eine Logzeile; beide Seiten muessen ab "delay=" gleich sein.
inline std::string StartSessionLine(bool isHost, const StartSession& s)
{
    std::string line = std::string("NETPLAY-STARTSESSION role=") + (isHost ? "host" : "guest");
    line += " delay=" + std::to_string(s.inputDelay);
    line += " checksum=" + std::to_string(s.checksumInterval);
    line += " frameCount=" + std::to_string(s.frameCount);
    line += " rng=";
    for (size_t i = 0; i < 5; ++i)
    {
        line += (i ? "," : "") + std::to_string(s.rng[i]);
    }
    line += " startInMap=" + std::to_string(s.startInMap);
    line += " level=" + std::to_string(s.level);
    line += " path=" + std::to_string(s.path);
    line += " camera=" + std::to_string(s.camera);
    line += " x=" + std::to_string(s.xpos);
    line += " y=" + std::to_string(s.ypos);
    line += " coopFree=" + std::to_string(s.freeRoam);
    return line;
}

} // namespace Netplay
