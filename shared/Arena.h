#pragma once
#include "GameTypes.h"

namespace tee {

// Fixed maps retain wire IDs 0 and 1. Each six-digit ID identifies
// one deterministic layout, including the choice of mirror symmetry.
enum class ArenaId : int { Baseplate, DM1 };
constexpr bool Generated(ArenaId id) { return int(id)>=100000 && int(id)<=999999; }
constexpr bool Mirrored(ArenaId id) { return Generated(id) && int(id)>=550000; }
constexpr bool ValidMap(int id) { return id==0 || id==1 || Generated(ArenaId(id)); }
ArenaId ParseMap(std::string_view text);
std::string ArenaLabel(ArenaId id);
const char *ArenaName(ArenaId id);

struct Terrain {
    V3 low, high;
};

struct Arena {
    ArenaId id{ArenaId::Baseplate};
    std::vector<Terrain> solids;
    V3 spawn{};
    std::array<V3,8> landings{};
    void Generate(std::vector<Bot> &bots,std::vector<Pickup> &pickups);
    float startYaw{};
    float halfWidth{198},halfDepth{198};

    void Load(ArenaId which,std::vector<Bot> &bots,std::vector<Pickup> &pickups);
    float SurfaceBelow(V3 feet) const;
    bool Grounded(V3 feet) const;
    void Constrain(V3 &feet,V3 &velocity) const;
    bool Cast(V3 origin,V3 direction,float &distance,V3 &normal,float margin=0) const;
};

} // namespace tee
