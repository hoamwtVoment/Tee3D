#include "Simulation.h"
#include "Tuning.h"

namespace ninslash {
namespace {

void Accelerate(V3 &velocity, V3 wish, bool grounded, float dt,const tuning::Rules &rules)
{
    const float decay = rules.Retention(grounded,dt);
    const V3 horizontal{velocity.x,0,velocity.z};
    V3 result = horizontal*decay;
    if(LenSq(wish)>.001f) {
        // Only cap new acceleration, not velocity carried from a prior
        // jump, hook or blast. Steering damps the perpendicular component.
        const float limit = (grounded ? rules.groundSpeed : rules.airSpeed)*tuning::SpeedUnit;
        const float accel = (grounded ? rules.groundAccel : rules.airAccel)*tuning::AccelUnit;
        const float along = Dot(horizontal,wish);
        const float steer = along+std::clamp(limit-along,0.f,accel*dt);
        result += wish*(steer-along*decay);
    }
    velocity.x = std::abs(result.x)>.001f ? result.x : 0;
    velocity.z = std::abs(result.z)>.001f ? result.z : 0;
}

} // namespace

void Simulation::PredictMovement(float dt)
{
    if(dt<=0 || spectator || respawn>0) return;
    // Reuse exactly the room's movement integrator without advancing combat,
    // replaying sounds, changing other players or collecting pickups.
    const bool advance=advanceWorld;
    auto targets=bots;
    auto events=std::move(sounds);
    advanceWorld=false;
    if(inputFrame.mousePressed[1] && hook.stage==HookLine::Stage::Returning) hook={};
    if(inputFrame.mouseDown[1] && !hook.Visible()) SyncCamera();
    MovePlayer(dt,true);
    advanceWorld=advance;
    bots=std::move(targets);
    sounds=std::move(events);
}

void Simulation::MovePlayer(float dt,bool predict)
{
    if(inputFrame.keysPressed[VK_SPACE] && (grounded || doubleJump)) {
        Sound(grounded ? Cue::Jump : Cue::AirJump,player+BodyOffset,.75f);
        velocity.y = (grounded ? rules.jump : rules.airJump)*tuning::SpeedUnit;
        doubleJump = grounded;
        grounded = false;
    }
    const auto& k = inputFrame.keysDown;
    const V3 ahead{std::sin(yaw), 0, -std::cos(yaw)};
    const V3 wish = Normalize(ahead*float(k['W']-k['S']) + Right()*float(k['D']-k['A']));
    const V3 before = player;
    // Subdivide long frames. Input edges are consumed above, once, and
    // friction is a fractional power of the reference 20ms time step.
    const int steps = std::max(1,int(std::ceil(dt*200)));
    const float step = dt/steps;
    for(int i=0;i<steps;++i) {
        if(respawn>0) {
            MoveTargets(step);
            ResolveBodies();
            CheckDevices(step,time-dt+(i+1)*step);
            continue;
        }
        Accelerate(velocity,wish,grounded,step,rules);
        if(chill>0) {
            const float drag=std::exp(-18.f*step);
            velocity.x*=drag;
            velocity.z*=drag;
        }
        velocity.y -= rules.gravity*tuning::AccelUnit*step;
        UpdateHook(step);
        MoveTargets(step);
        const bool landing=!grounded && velocity.y<-4;
        if(grounded && velocity.y<=0) player.z+=arena.BeltSpeed(player)*step;
        player += tuning::Displacement(velocity,step);
        ResolveBodies();
        if(!predict) CheckDevices(step,time-dt+(i+1)*step);
        if(landing && grounded) Sound(Cue::Land,player,.52f);
    }
    if(grounded)
        stride=std::fmod(stride+std::hypot(player.x-before.x,player.z-before.z)*1.45f,2*PI);
    if(hook.Attached() && hook.anchor>=0) {
        const Bot &b=bots[hook.anchor];
        hook.point=b.pos+BodyOffset+Normalize(player-b.pos)*BodyRadius;
    }
}

} // namespace ninslash
