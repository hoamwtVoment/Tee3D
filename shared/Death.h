#pragma once
#include "GameTypes.h"

namespace tee {

// A simulation owns its projectiles even after switching weapons. Record
// lethal damage at impact, not by comparing two players' later snapshots.
struct Death {
    static constexpr int Self=0,FirstBot=101,World=-1;
    int victim; // Self, human seat, or FirstBot + bot index.
    int cause;  // Weapon at impact, or World for environmental damage.
};

} // namespace tee
