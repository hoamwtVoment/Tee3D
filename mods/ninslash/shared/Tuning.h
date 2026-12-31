#pragma once

#include "Common.h"

namespace ninslash::tuning {

// Convert a flat game's visual reference scale to a 3D world in seconds.
// Use the visible 41px disc, not the entire transparent 64px atlas cell.
constexpr float UnitsPerPixel = 1.72f / 41.f;
constexpr float TickRate = 50;
constexpr float SpeedUnit = UnitsPerPixel * TickRate;
constexpr float AccelUnit = SpeedUnit * TickRate;

constexpr float BlastRadius = 135 * UnitsPerPixel;
constexpr float BlastCore = 48 * UnitsPerPixel;
constexpr float BlastImpulse = 12 * SpeedUnit;
constexpr float BounceTime = .15f;
constexpr float BeamFade = .23f;
constexpr float BurstTime = .9f;

// Editable values use console units, not metres/second. Each simulation
// owns its rules: a network match must never modify the local sandbox.
struct Rules {
    float gravity=.5f;
    float groundSpeed=10,groundAccel=2,groundFriction=.5f;
    float airSpeed=5,airAccel=1.5f,airFriction=.95f;
    float jump=13.2f,airJump=12;
    float hookLength=380,hookSpeed=80,hookDragAccel=3,hookDragSpeed=15,hookDuration=1.2f;
    float playerCollision=1,playerHooking=1;
    float shotgunHitscan=1,shotgunSpeed=2750;
    float laserReach=800,laserDamage=5;
    float gunSpeed=2200,gunFireDelay=125;
    float grenadeSpeed=1400,grenadeCurvature=7;
    float LobGravity() const { return grenadeCurvature*200*UnitsPerPixel; }
    float Retention(bool grounded,float dt) const {
        return std::pow(grounded ? groundFriction : airFriction,dt*TickRate);
    }
    bool operator==(const Rules &) const = default;
};

constexpr float GroundSpeed=Rules{}.groundSpeed*SpeedUnit;
constexpr float AirSpeed=Rules{}.airSpeed*SpeedUnit;
constexpr float LaserTravel=Rules{}.laserReach*UnitsPerPixel;

struct Parameter {
    std::string_view name;
    float Rules::*field;
    float low,high;
    bool toggle=false;
    bool Valid(float v) const { return v>=low && v<=high && (!toggle || v==0 || v==1); }
};
inline constexpr Parameter Parameters[]={
    {"gravity",&Rules::gravity,0,3},
    {"ground_control_speed",&Rules::groundSpeed,0,40},
    {"ground_control_accel",&Rules::groundAccel,0,20},
    {"ground_friction",&Rules::groundFriction,0,1},
    {"air_control_speed",&Rules::airSpeed,0,40},
    {"air_control_accel",&Rules::airAccel,0,20},
    {"air_friction",&Rules::airFriction,0,1},
    {"ground_jump_impulse",&Rules::jump,0,40},
    {"air_jump_impulse",&Rules::airJump,0,40},
    {"hook_length",&Rules::hookLength,0,2000},
    {"hook_fire_speed",&Rules::hookSpeed,1,250},
    {"hook_drag_accel",&Rules::hookDragAccel,0,20},
    {"hook_drag_speed",&Rules::hookDragSpeed,0,50},
    {"hook_duration",&Rules::hookDuration,0,30},
    {"player_collision",&Rules::playerCollision,0,1,true},
    {"player_hooking",&Rules::playerHooking,0,1,true},
    {"shotgun_hitscan",&Rules::shotgunHitscan,0,1,true},
    {"shotgun_speed",&Rules::shotgunSpeed,1,5000},
    {"laser_reach",&Rules::laserReach,1,3000},
    {"laser_damage",&Rules::laserDamage,0,20},
    {"gun_speed",&Rules::gunSpeed,1,5000},
    {"gun_fire_delay",&Rules::gunFireDelay,50,1000},
    {"grenade_speed",&Rules::grenadeSpeed,100,4000},
    {"grenade_curvature",&Rules::grenadeCurvature,0,30}
};
const Parameter *Find(std::string_view name);
std::string Describe(const Parameter &param,const Rules &rules);
bool Edit(Rules &rules,std::string_view name,std::string_view value,std::string &result);

inline V3 Displacement(V3 velocity, float dt) {
    // Compress horizontal travel beyond running speed, not stored momentum.
    constexpr float threshold = 550 * UnitsPerPixel, range = 2000 * UnitsPerPixel;
    const float excess = std::max(0.f, Len(velocity)-threshold);
    const float distance = dt*std::pow(1.4f,-excess/range);
    return {velocity.x*distance, velocity.y*dt, velocity.z*distance};
}

} // namespace ninslash::tuning
