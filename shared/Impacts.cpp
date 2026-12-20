#include "Simulation.h"
#include "Tuning.h"

namespace tee {

void Simulation::CastBeam(V3 origin, V3 direction, float remaining, bool allowBounce, float age)
{
    const Contact hit = Trace(origin,direction,remaining);
    V3 end = origin+direction*hit.distance;
    if(hit.floor && arena.id==ArenaId::Baseplate && std::abs(end.y)<.0001f) end.y=0;
    const bool reflects = allowBounce && hit.floor && remaining-hit.distance>.001f;
    beams.push_back({origin,end,age,reflects,hit.normal});
    if(hit.bot>=0 && rules.laserDamage>0) HitBot(hit.bot,rules.laserDamage,end);
}

void Simulation::UpdateBeams(float dt)
{
    // Evaluate a rebounding segment only when the pulse leaves the plate.
    // The target may have moved since the initial impact. Copy the segment
    // before CastBeam can grow the vector; don't tick the new one twice.
    const size_t count = beams.size();
    for(size_t i=0;i<count;++i) {
        const Beam old = beams[i];
        const float now = old.age+dt;
        beams[i].age=now;
        if(!old.reflects || old.age>=tuning::BounceTime || now<tuning::BounceTime)
            continue;
        const V3 incoming=old.b-old.a;
        Sound(Cue::Bounce,old.b,.90f);
        const V3 normal=old.normal;
        const V3 reflected=Normalize(incoming-normal*(2*Dot(incoming,normal)));
        const float left=rules.laserReach*tuning::UnitsPerPixel-Len(incoming);
        if(left>0) CastBeam(old.b,reflected,left,false,now-tuning::BounceTime);
    }
    std::erase_if(beams,[](const Beam& beam) {
        return beam.age>=tuning::BeamFade+(beam.reflects ? tuning::BounceTime : 0);
    });
}

void Simulation::Explode(V3 at)
{
    effects.push_back({EffectKind::Burst,at});
    Sound(Cue::Burst,at);
    // A single impulse per body at detonation. The expanding visible wave is
    // short-lived feedback, not a second collision or a frame-rate based force.
    auto apply = [&](V3 pos,V3 &speed) {
        const V3 offset=pos+BodyOffset-at;
        const float distance=Len(offset);
        const float scale=std::clamp((tuning::BlastRadius-distance)/
                                     (tuning::BlastRadius-tuning::BlastCore),0.f,1.f);
        if(scale==0) return 0;
        V3 out = distance>.0001f ? offset/distance : V3{0,1,0};
        // Glancing hits on a resting character lift it above ground friction.
        // An airborne character instead keeps the full radial direction.
        if(arena.Grounded(pos) && out.y>-.55f)
            out.y=std::max(out.y,.34f);
        speed += Normalize(out)*(scale*tuning::BlastImpulse);
        return int(6*scale);
    };
    for(int i=0;i<int(bots.size());++i) {
        Bot &target=bots[i];
        if(!target.alive) continue;
        const int damage=apply(target.pos,target.velocity);
        if(damage>0) {
            const V3 center=target.pos+BodyOffset;
            HitBot(i,float(damage),center+Normalize(at-center)*BodyRadius);
        }
    }
    if(spectator || respawn>0) return;
    const int damage=apply(player,velocity);
    if(velocity.y>0) grounded=false;
    if(damage>0) TakeDamage(float(std::max(1,damage/2)));
}

} // namespace tee
