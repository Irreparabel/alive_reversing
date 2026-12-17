#pragma once

#include "../Types.hpp"

// COOP: Eingabeweg im Netzwerkspiel. Header-only und engine-frei.
namespace Netplay {

// Wird in Task 8 von der Sitzung umgesetzt.
struct INetplayDriver
{
    virtual bool InSession() const = 0;

    // Ein Lockstep-Takt: plant localPad genau einmal ein und blockiert, bis der
    // Frame bereit ist. false, wenn die Sitzung dabei endet (out ist dann ungueltig).
    virtual bool Tick(u32 localPad, u32 out[2]) = 0;

    // Aufruf am Ende jedes Simulationsframes (BaseGameAutoPlayer::ValidateObjectStates).
    virtual void OnFrameEnd() = 0;

    virtual ~INetplayDriver() = default;
};

// Ein Takt ist genau ein InputObject::Update: GetInput(0) taktet, GetInput(1) liest
// Pad 1 aus demselben Frame nach. Nur Pad 0 erzeugt Takte, daher fuehrt ein
// wiederholtes GetInput(1) oder ein ausgelassenes (AE-Demoabbruch) nie zu einem
// zweiten Takt oder zweiten Einplanen des lokalen Pads.
class NetplayInput final
{
public:
    u32 Get(INetplayDriver& d, u32 padIdx, u32 (*readLocal)(void*), void* ctx)
    {
        if (!d.InSession())
        {
            mFrame[0] = 0;
            mFrame[1] = 0;
            return padIdx == 0 ? readLocal(ctx) : 0;
        }

        if (padIdx == 0)
        {
            const u32 local = readLocal(ctx);
            u32 out[2] = {0, 0};
            if (!d.Tick(local, out))
            {
                mLost = true;
                mFrame[0] = 0;
                mFrame[1] = 0;
                return 0;
            }
            mFrame[0] = out[0];
            mFrame[1] = out[1];
            return mFrame[0];
        }

        return padIdx == 1 ? mFrame[1] : 0;
    }

    bool SessionLost() const
    {
        return mLost;
    }

private:
    u32 mFrame[2] = {0, 0};
    bool mLost = false;
};

} // namespace Netplay
