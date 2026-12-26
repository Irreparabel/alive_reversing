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

// COOP: Sind beide Abes tot, geht es ohne Frage zum Speicherpunkt zurueck.
struct BothDeadState
{
    bool mLatched = false;
    u32 mFrame = 0;
};

constexpr u32 kBothDeadDelayFrames = 60; // die Todesbewegung des zweiten soll zu sehen sein

// true: jetzt neu laden. Einmal gemerkt zaehlt, auch wenn der erste inzwischen wieder aufsteht.
inline bool StepBothDead(BothDeadState& s, bool bothDown, bool haveCheckpoint, bool mapIdle, u32 frame)
{
    if (!s.mLatched)
    {
        if (bothDown && haveCheckpoint)
        {
            s.mLatched = true;
            s.mFrame = frame;
        }
        return false;
    }
    if (!mapIdle || frame - s.mFrame < kBothDeadDelayFrames)
    {
        return false;
    }
    s.mLatched = false;
    return true;
}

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
