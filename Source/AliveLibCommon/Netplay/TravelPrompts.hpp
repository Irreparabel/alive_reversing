#pragma once

#include "../Types.hpp"
#include "TransitionPrompt.hpp"

// COOP: Abfrage beim Abschnittswechsel im Spiel (Task 11). Header-only und engine-frei, damit netplay_unit_test die
// Regeln fuer zwei Spieler ohne Engine prueft. Die Engine (CoopState.cpp) fuellt je Takt die Eingaben aus dem
// Simulationszustand und dem Lockstep-Frame; nichts hier haengt am lokal gezeigten Bild.

// COOP: Antwort-Bits in der AE-Eingabe (Input.hpp: 0x2000000 und 0x4000000 sind in AE und AO unbelegt). Sie gehen als
// Teil des Pads durch den Lockstep; die AO-Umrechnung (AEInputCommandsToAOInputCommands) laesst sie fallen, also
// tun sie im Spiel sonst nichts.
constexpr u32 kCoopYes = 1u << 25;
constexpr u32 kCoopNo = 1u << 26;

// COOP: Art des Ausgangs. Rand und Portal kann man nicht "zuruecknehmen" wie Tuer und Brunnen: am Rand geht der
// Spieler einfach weg, im Portal steckt er fest.
enum class TravelExitKind : s16
{
    eNone = 0,
    eEdge = 1,   // Bildschirmrand mit PathTransition
    eDoor = 2,   // Tuer in einen anderen Pfad/Level, der Spieler wartet in der Tuer
    eWell = 3,   // Express-Brunnen, der Spieler wartet im Brunnen
    ePortal = 4, // Vogelportal, der Spieler wartet im Portal
};

// COOP: Ein Ausgang: Art, Ziel und Herkunft (Lage des Ausloesers, z. B. der Tuer), damit "am selben Ausgang" eindeutig ist.
struct TravelExit
{
    TravelExitKind mKind = TravelExitKind::eNone;
    s16 mLevel = 0;
    s16 mPath = 0;
    s16 mCamera = 0;
    s16 mSrcX = 0;
    s16 mSrcY = 0;
};

inline bool SameTravelExit(const TravelExit& a, const TravelExit& b)
{
    return a.mKind != TravelExitKind::eNone && a.mKind == b.mKind && a.mLevel == b.mLevel && a.mPath == b.mPath
        && a.mCamera == b.mCamera && a.mSrcX == b.mSrcX && a.mSrcY == b.mSrcY;
}

// COOP: Tuer und Brunnen: der Wartende kann wieder herauskommen (eigenes Nein oder Ablehnung).
inline bool TravelExitCanBackOut(TravelExitKind kind)
{
    return kind == TravelExitKind::eDoor || kind == TravelExitKind::eWell;
}

// COOP: Nach einer Ablehnung im Portal (kein Zurueck) wird nach so vielen Takten erneut gefragt, sonst haenge der
// Wartende fuer immer im Portal.
constexpr u32 kReaskFrames = 300;

constexpr u32 kTravelSlots = 2;

// COOP: Eingaben eines Slots in einem Takt.
struct TravelSlotIn
{
    TravelExit mExit; // wo der Slot gerade an einem Ausgang steht oder wartet (eNone: nirgends)
    bool mAlive;      // lebt (aktiver Slot)
    bool mBusy;       // besitzt einen Gegner oder reitet Elum (Spec: muss das erst beenden)
    bool mYes;        // kCoopYes in diesem Takt NEU gedrueckt (Lockstep-Frame)
    bool mNo;         // kCoopNo in diesem Takt NEU gedrueckt
};

struct TravelSlotState
{
    PromptState mPrompt;
    u32 mRefusedFrames = 0; // Takte seit einer Ablehnung, waehrend der Slot im Portal festsitzt
};

struct TravelSlotOut
{
    PromptAction mAction = PromptAction::eNone;
    bool mGrant = false;   // darf jetzt reisen (der Ausgang laesst ihn im naechsten Durchlauf durch)
    bool mBackOut = false; // soll aus Tuer bzw. Brunnen wieder herauskommen
};

// COOP: Ein Takt fuer beide Slots. Slot r fragt, der andere Slot o antwortet mit seinen Tasten.
// - Hoechstens eine Reise je Takt (Slot-Reihenfolge): sagen beide gleichzeitig Ja zum anderen, oder stehen beide am
//   selben Ausgang, reist nur der erste; die Abfrage des anderen wird vergessen (er wird mitgenommen). Das gilt in beide
//   Richtungen: reist Slot 1, wird auch eine Abfrage von Slot 0 aus demselben Takt vergessen (Abschluss-Review A-M1).
// - Wer in Tuer oder Brunnen wartet und selbst Nein drueckt, kommt wieder heraus - aber nur, wenn ihn der andere nicht
//   gerade fragt (dann ist das Nein dessen Antwort). So haengt der Wartende nie fest, auch wenn der andere besetzt ist.
// - Lehnt der andere ab, kommt der Wartende aus Tuer bzw. Brunnen heraus; im Portal wird nach kReaskFrames erneut gefragt.
inline void StepTravelPrompts(TravelSlotState st[kTravelSlots], const TravelSlotIn in[kTravelSlots], bool inSession, TravelSlotOut out[kTravelSlots])
{
    bool travelThisTick = false;
    bool openBefore[kTravelSlots] = {};
    for (u32 r = 0; r < kTravelSlots; r++)
    {
        openBefore[r] = st[r].mPrompt.mOpen; // ein Nein beantwortet zuerst eine Frage, die zu Beginn des Takts offen war
    }
    for (u32 r = 0; r < kTravelSlots; r++)
    {
        const u32 o = 1 - r;
        out[r] = TravelSlotOut{};
        const TravelExitKind kind = in[r].mExit.mKind;
        const bool atExit = kind != TravelExitKind::eNone;

        if (atExit && travelThisTick)
        {
            st[r] = TravelSlotState{};
            continue;
        }

        if (atExit && TravelExitCanBackOut(kind) && in[r].mNo && !openBefore[o])
        {
            st[r].mPrompt.mOpen = false;
            st[r].mPrompt.mRefused = true; // bis er draussen ist, nicht neu fragen
            out[r].mBackOut = true;
            continue;
        }

        if (atExit && kind == TravelExitKind::ePortal && st[r].mPrompt.mRefused && !st[r].mPrompt.mOpen)
        {
            if (++st[r].mRefusedFrames >= kReaskFrames)
            {
                st[r].mPrompt.mRefused = false;
                st[r].mRefusedFrames = 0;
            }
        }
        if (!atExit)
        {
            st[r].mRefusedFrames = 0;
        }

        PromptInput pin{};
        pin.requesterAtExit = atExit;
        pin.otherAtSameExit = SameTravelExit(in[r].mExit, in[o].mExit);
        pin.otherAlive = in[o].mAlive;
        pin.otherBusy = in[o].mBusy;
        pin.yesPressed = in[o].mYes;
        pin.noPressed = in[o].mNo;
        pin.inSession = inSession;

        const PromptAction action = StepPrompt(st[r].mPrompt, pin);
        out[r].mAction = action;
        if (action == PromptAction::eTravel)
        {
            out[r].mGrant = true;
            travelThisTick = true;
        }
        else if (action == PromptAction::eDeclined)
        {
            st[r].mRefusedFrames = 0;
            out[r].mBackOut = TravelExitCanBackOut(kind);
        }
    }
    // Abschluss-Review A-M1: ein spaeterer Slot reist - die Abfrage eines frueheren Slots an einem Ausgang ist vergessen.
    for (u32 g = 0; g < kTravelSlots; g++)
    {
        if (!out[g].mGrant)
        {
            continue;
        }
        for (u32 r = 0; r < g; r++)
        {
            if (in[r].mExit.mKind != TravelExitKind::eNone)
            {
                st[r] = TravelSlotState{};
                out[r] = TravelSlotOut{};
            }
        }
    }
}

// COOP: Fragt gerade jemand den Slot asked (eine offene Abfrage eines anderen Slots)?
inline bool TravelPromptAsks(const TravelSlotState st[kTravelSlots], u32 asked)
{
    for (u32 r = 0; r < kTravelSlots; r++)
    {
        if (r != asked && st[r].mPrompt.mOpen)
        {
            return true;
        }
    }
    return false;
}

// COOP: -netbot_answer: der Bot drueckt seine Antwort 60 Takte nach Erscheinen der Frage und danach alle 60 Takte
// erneut (je ein Takt, also eine Flanke), solange sie offen bleibt. askedTicks: Takte, die die Frage schon offen ist
// (1 = erster Takt). answer: 0 aus, 1 Ja, 2 Nein. Liefert die zu setzenden Bits.
inline u32 BotAnswerBits(u32 askedTicks, u8 answer)
{
    if (answer == 0 || askedTicks < 60 || askedTicks % 60 != 0)
    {
        return 0;
    }
    return answer == 1 ? kCoopYes : kCoopNo;
}
