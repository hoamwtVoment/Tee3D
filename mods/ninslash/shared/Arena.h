#pragma once
#include "GameTypes.h"

namespace ninslash {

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

enum class Device { Acid, Saw, Flame, Laser, Belt };

struct Mechanism {
    Device kind;
    V3 at; // top of the supporting platform, lengthwise along Z
    float halfLength, phase, direction;
    static constexpr float HalfWidth=1.25f, Speed=10.f;
    float Cycle(float time) const { return std::fmod(time+phase,4.f); }
    bool Active(float time) const { return Cycle(time)<1.35f; }
    bool Warning(float time) const { return Cycle(time)>=3.f; }
    V3 Blade(float time) const {
        return at+V3{0,.68f,(halfLength-1.1f)*std::sin((time+phase)*2.f)};
    }
    float Damage(V3 feet,float time) const;
};

struct Arena {
    ArenaId id{ArenaId::Baseplate};
    std::vector<Terrain> solids;
    std::vector<Mechanism> devices;
    float BeltSpeed(V3 feet) const;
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

} // namespace ninslash
