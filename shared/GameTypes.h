#pragma once

#include "Common.h"

namespace tee {

enum Weapon { Hammer = 0, Gun, Shotgun, Grenade, Rifle, WeaponCount };
enum class PickupType { WeaponItem, HealthItem, ArmorItem };
enum class EffectKind { Hit, Frag, Spawn, Burst, Pickup };

// World-space frame shared by the mesh and its temporary collision hull.
// Local +Z points out of the mouth.
struct ShrinePose {
    V3 base,x,z;
    float open, bones;
    V3 Local(V3 v) const { return {Dot(v,x),v.y,Dot(v,z)}; }
    V3 World(V3 v) const { return x*v.x+V3{0,v.y,0}+z*v.z; }
};

// A cast is anchored in the world, not to the player's current weapon or aim.
struct Shrine {
    static constexpr float Open=1.6f, Duration=60.f, End=Open+Duration;
    static constexpr float Emerge=Open-.25f, Jaw=Open+2.40f, Skulls=Open+3.39f;
    static constexpr float Radius=140.f; // The reduced range in episode 41.
    V3 origin{};
    float yaw{},age{-1};
    int peerId{};
    float groundY{},platformY{};
    bool Active() const { return age>=0 && age<End; }
    bool Contains(V3 position) const { return LenSq(position-origin)<=Radius*Radius; }
    ShrinePose Pose() const;
};

struct HookLine {
    enum class Stage { Idle, Flying, Attached, Returning, Spent };
    static constexpr int ShrineAnchor=-2; // -1 is permanent map geometry.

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

// Targets have no input, AI, or home-seeking behaviour. Their position
// changes only in response to outside forces, never of their own accord.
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

} // namespace tee
