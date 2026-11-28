#include "stdafx_ao.h"
#include "CoopState.hpp"

namespace AO {

CoopState& Coop()
{
    static CoopState sCoop;
    return sCoop;
}

} // namespace AO
