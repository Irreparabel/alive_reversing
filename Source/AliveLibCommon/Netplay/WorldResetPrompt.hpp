#pragma once

#include "../Types.hpp"

// COOP: Stirbt ein Mudokon, werden beide gefragt, ob es zurueck zum Speicherpunkt geht. Header-only und engine-frei.
enum class WorldResetAction
{
    eNone,
    eAsk,
    eReset,
    eDeclined,
};

struct WorldResetIn
{
    s32 mKilled = 0;           // Zaehler getoeteter Mudokons
    s32 mCheckpointKilled = 0; // derselbe Zaehler im Speicherpunkt
    bool mBlocked = false;     // gerade nicht fragen und keine Antworten werten
    bool mYes[2] = {};         // in diesem Takt neu gedrueckt
    bool mNo[2] = {};
};

struct WorldResetState
{
    bool mStarted = false;
    s32 mSeenKilled = 0;
    bool mWanted = false; // ein Tod, nach dem noch nicht gefragt wurde
    bool mOpen = false;
    bool mYes[2] = {};
};

inline WorldResetAction StepWorldReset(WorldResetState& s, const WorldResetIn& in)
{
    if (!s.mStarted)
    {
        s.mStarted = true;
        s.mSeenKilled = in.mKilled;
    }
    if (in.mKilled > s.mSeenKilled)
    {
        s.mWanted = true;
    }
    s.mSeenKilled = in.mKilled;

    // Der Speicherpunkt enthaelt alle Tode schon: Zuruecksetzen brachte niemanden zurueck.
    if (in.mCheckpointKilled >= in.mKilled)
    {
        s.mWanted = false;
        s.mOpen = false;
        return WorldResetAction::eNone;
    }
    if (in.mBlocked)
    {
        return WorldResetAction::eNone;
    }
    if (!s.mOpen)
    {
        if (!s.mWanted)
        {
            return WorldResetAction::eNone;
        }
        s.mWanted = false;
        s.mOpen = true;
        s.mYes[0] = s.mYes[1] = false;
        return WorldResetAction::eAsk;
    }
    s.mWanted = false; // weitere Tode deckt die offene Frage ab
    if (in.mNo[0] || in.mNo[1])
    {
        s.mOpen = false;
        return WorldResetAction::eDeclined;
    }
    s.mYes[0] = s.mYes[0] || in.mYes[0];
    s.mYes[1] = s.mYes[1] || in.mYes[1];
    if (s.mYes[0] && s.mYes[1])
    {
        s.mOpen = false;
        return WorldResetAction::eReset;
    }
    return WorldResetAction::eNone;
}
