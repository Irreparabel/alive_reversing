#pragma once

#include "../AliveLibCommon/Netplay/CoopPlayers.hpp"

namespace AO {

class Abe;

// COOP: einziger neuer Zustandshalter des Zwei-Spieler-Coop in AO
struct CoopState final
{
    CoopPlayers<Abe*> mPlayers;
};

CoopState& Coop();

} // namespace AO
