#pragma once

#include "Modules.h"

namespace ninslash {

enum class PickupType { WeaponItem, HealthItem, ArmorItem };
enum class EffectKind { Hit, Frag, Spawn, Burst, Pickup };

struct HookLine {
    enum class Stage { Idle, Flying, Attached, Returning, Spent };

    Stage stage{Stage::Idle};
    V3 point{}, direction{};
    float cable{}, travel{}, attachedTime{};
    int anchor{-1};

    bool Attached() const { return stage==Stage::Attached; }
    bool Visible() const { return stage!=Stage::Idle && stage!=Stage::Spent; }
    void Release() {
        if(Visible()) stage=Stage::Returning;
        anchor=-1;
    }
};

// Offline AI steering is separate from impulses and remote avatar state.
struct Bot {
    V3 pos{};
    float yaw{};
    int color{};
    Weapon weapon{Gun};
    float health{10}, respawn{}, hitFlash{}, spawnFlash{};
    bool alive{true};
    V3 spawn{}, velocity{};
    bool kicked{},spectator{};
    int peerId{};
    float pitch{},attackAge{100},stride{};
    bool hammerFromLeft{},hooking{};
    V3 hookPoint{};
    int emote{-1};
    float armor{}; // Authority-only proxy state, not part of the snapshot.
    bool doubleJump{true};
    bool typing{};
    float chill{}, hazardDelay{};
    V3 steering{};
    float thinkDelay{}, fireDelay{}, jumpDelay{};
};

struct Tracer {
    V3 start,end;
    float age{};
    static constexpr float Lifetime=.105f;
};

struct Projectile {
    V3 pos, vel;
    float life{}, fuse{};
    int owner{};
    Weapon weapon{Gun};
    bool explosive{};
    int bounces{};
    float power{1};
    int pierced{-1};
    bool returning{};
};

struct Beam {
    V3 a, b;
    float age{};
    bool reflects{};
    V3 normal{0,1,0};
};

struct Pickup {
    Weapon weapon;
    V3 pos;
    float timer{};
    bool visible{true};
    PickupType type{PickupType::WeaponItem};
};

struct Effect {
    EffectKind kind;
    V3 pos;
    float age{};
    int team{-1};
};

} // namespace ninslash
