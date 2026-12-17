#pragma once

#include <optional>

#include "Protocol.hpp"

// COOP: Pruefung des Hello der Gegenstelle. Header-only und engine-frei.
namespace Netplay {

// Prueft in der Reihenfolge Magic, Protokoll, Build, Daten; der erste Treffer gewinnt.
// Eine Pruefsumme von 0 heisst "nicht lesbar" und passt nie, auch nicht zu einer zweiten 0.
inline std::optional<RejectReason> CheckHello(const Hello& remote, const Hello& local)
{
    if (remote.magic != local.magic)
    {
        return RejectReason::BadMagic;
    }

    if (remote.protocolVersion != local.protocolVersion)
    {
        return RejectReason::Protocol;
    }

    if (remote.buildId == 0 || remote.buildId != local.buildId)
    {
        return RejectReason::Build;
    }

    if (remote.dataHash == 0 || remote.dataHash != local.dataHash)
    {
        return RejectReason::Data;
    }

    return std::nullopt;
}

// UTF-8. Der Wert kommt ungeprueft aus dem Netz, daher der Default-Zweig.
inline const char* RejectText(RejectReason r)
{
    switch (r)
    {
        case RejectReason::BadMagic:
            return "Gegenstelle ist kein Abe-Coop.";
        case RejectReason::Protocol:
            return "Unterschiedliche Protokollversion.";
        case RejectReason::Build:
            return "Unterschiedliche relive.exe \xe2\x80\x93 beide brauchen dieselbe Datei.";
        case RejectReason::Data:
            return "Unterschiedliche Spieldaten (.lvl) \xe2\x80\x93 beide brauchen dieselbe Fassung.";
        case RejectReason::Busy:
            return "Der Host hat schon einen Mitspieler.";
        case RejectReason::Code:
            return "Falscher Sitzungscode.";
        case RejectReason::Locked:
            return "Zu viele falsche Sitzungscodes \xe2\x80\x93 der Host nimmt keine Mitspieler mehr an.";
        default:
            return "Verbindung abgelehnt.";
    }
}

} // namespace Netplay
