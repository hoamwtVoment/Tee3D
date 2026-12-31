#include "Simulation.h"
#include "Tuning.h"

namespace ninslash {

Simulation::Contact Simulation::HookTrace(V3 origin,V3 direction,float length) const
{
    if(rules.playerHooking) return Trace(origin,direction,length);
    Contact result{length};
    result.floor=arena.Cast(origin,direction,result.distance,result.normal);
    return result;
}

Simulation::HookHint Simulation::HookTarget() const
{
    if(spectator || respawn || rules.hookLength<=0 || rules.hookSpeed<=0) return HookHint::None;
    if(hook.Attached()) return hook.anchor>=0 ? HookHint::Character : HookHint::Terrain;
    if(hook.stage!=HookLine::Stage::Idle) return HookHint::None;
    const float reach=rules.hookLength*tuning::UnitsPerPixel;
    const auto hit=HookTrace(player+BodyOffset,WorldAim(),std::max(160.f,reach));
    if(!hit.floor && hit.bot<0) return HookHint::None;
    if(hit.distance>reach) return HookHint::Far;
    return hit.bot>=0 ? HookHint::Character : HookHint::Terrain;
}

void Simulation::UpdateHook(float dt)
{
    const float reach=rules.hookLength*tuning::UnitsPerPixel;
    const float outwardSpeed=rules.hookSpeed*tuning::SpeedUnit, returnSpeed=112.f;
    const float pullSpeed=rules.hookDragSpeed*tuning::SpeedUnit;
    const float pullAccel=rules.hookDragAccel*tuning::AccelUnit;
    using Stage = HookLine::Stage;
    const bool held = inputFrame.mouseDown[1] && reach>0;
    const V3 center = player+BodyOffset;
    if(!held) {
        if(hook.stage==Stage::Spent) hook = {};
        hook.Release();
    } else if(hook.stage==Stage::Idle) {
        hook.stage = Stage::Flying;
        hook.point = center;
        hook.direction = WorldAim();
    }
    if(!hook.Visible()) return;

    if(hook.stage==Stage::Returning) {
        const V3 back = center-hook.point;
        if(Len(back)<=returnSpeed*dt+BodyRadius) {
            hook = {};
            if(held) hook.stage=Stage::Spent;
        } else {
            hook.point += Normalize(back)*(returnSpeed*dt);
        }
        return;
    }

    // Only the launch samples aim. Mouse motion afterwards does not drag
    // the travelling tip, or the already anchored end, around the scene.
    if(hook.stage==Stage::Flying) {
        if(hook.travel>=reach) { hook.Release(); return; }
        const float step = std::min(reach-hook.travel,outwardSpeed*dt);
        const auto hit=HookTrace(hook.point,hook.direction,step);
        hook.point += hook.direction*hit.distance;
        hook.travel += hit.distance;
        if(hit.bot>=0 || hit.floor) {
            hook.stage = Stage::Attached;
            Sound(hit.bot>=0 ? Cue::HookPlayer : Cue::HookPlate,hook.point,.88f);
            hook.attachedTime = 0;
            hook.anchor = hit.bot;
            hook.cable = Len(hook.point-center);
        } else if(hook.travel>=reach-.0001f) {
            // Reaching maximum length in empty space is not a collision
            // with a no-hook tile. Launch, flight and retraction are silent.
            hook.Release();
        }
        return;
    }

    if(hook.anchor>=0) {
        // Only body attachments time out. Holding a spent hook doesn't
        // launch it again: the player must release and press once more.
        hook.attachedTime+=dt;
        if(!rules.playerHooking || hook.attachedTime+1.e-5f>=rules.hookDuration ||
           hook.anchor>=int(bots.size())) {
            hook.Release();
            return;
        }
        Bot &target=bots[hook.anchor];
        const V3 toPlayer=player-target.pos;
        const float distance=Len(toPlayer);
        if(!target.alive || distance>reach+6) {
            hook.Release();
            return;
        }
        const V3 direction=Normalize(toPlayer);
        hook.point=target.pos+BodyOffset+direction*BodyRadius;
        // Take up slack firmly at range and brake before contacting the
        // player. Running sideways with the button down drags the target.
        const float closing=std::max(0.f,distance-1.96f);
        const float pull=pullAccel*(distance/reach);
        const float desired=std::min(pullSpeed,closing*8.f);
        const float current=Dot(target.velocity,direction);
        const float impulse=std::clamp(desired-current,-pullAccel*dt,1.5f*pull*dt);
        const V3 lateral=target.velocity-direction*current;
        target.velocity+=direction*impulse-lateral*(1-std::exp(-9.f*dt));
        if(closing>0)
            velocity+=-direction*(pull*.25f*dt);
        return;
    }

    const V3 offset = hook.point-center;
    const float distance = Len(offset);
    if(distance>reach+6) {
        hook.Release();
        return;
    }
    // A patch of ground, unlike a character, is immovable.
    hook.cable = std::max(1.35f,hook.cable-pullSpeed*dt);
    if(distance > hook.cable) {
        V3 pull = Normalize(offset)*(pullAccel*dt);
        if(pull.y<0) pull.y*=.30f;
        V3 result=velocity+pull;
        if(Len(result)<pullSpeed || LenSq(result)<LenSq(velocity)) velocity=result;
    }
}

} // namespace ninslash
