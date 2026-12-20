#pragma once

#include "../Types.hpp"

// COOP: Abfrage beim Abschnittswechsel (Task 10). Reine Entscheidungslogik, header-only und engine-frei,
// damit netplay_unit_test sie ohne Engine prueft. Pro Takt wird StepPrompt einmal aufgerufen.
enum class PromptAction
{
    eNone,
    eAsk,
    eTravel,
    eDeclined,
};

struct PromptInput
{
    bool requesterAtExit;
    bool otherAtSameExit;
    bool otherAlive;
    bool otherBusy;
    bool yesPressed;  // yes/no = in diesem Takt NEU gedrueckt
    bool noPressed;
    bool inSession;
};

struct PromptState
{
    bool mOpen = false;
    bool mRefused = false;
};

// COOP: Verlaesst der Anfragende den Ausgang, ist die Abfrage vergessen und die Sperre nach Nein aufgehoben.
// Ist der andere tot, nicht mehr in der Sitzung oder schon am selben Ausgang, folgt der Anfragende ohne Frage.
// Sonst wird beim ersten Takt gefragt; die Tasten dieses Takts zaehlen dabei nicht.
// Offen: Nein sperrt bis zum Verlassen des Ausgangs. Ja reist nur, wenn der andere nicht besetzt ist.
inline PromptAction StepPrompt(PromptState& s, const PromptInput& in)
{
    if (!in.requesterAtExit)
    {
        s = PromptState{};
        return PromptAction::eNone;
    }

    if (!in.inSession || !in.otherAlive || in.otherAtSameExit)
    {
        s.mOpen = false;
        return PromptAction::eTravel;
    }

    if (!s.mOpen)
    {
        if (s.mRefused)
        {
            return PromptAction::eNone;
        }
        s.mOpen = true;
        return PromptAction::eAsk;
    }

    if (in.noPressed)
    {
        s.mOpen = false;
        s.mRefused = true;
        return PromptAction::eDeclined;
    }

    if (in.yesPressed && !in.otherBusy)
    {
        s.mOpen = false;
        return PromptAction::eTravel;
    }

    return PromptAction::eNone;
}
