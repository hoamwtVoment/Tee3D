#include "Simulation.h"

namespace ninslash {

float Arena::BeltSpeed(V3 feet) const
{
    for(const auto &d:devices) {
        if(d.kind!=Device::Belt) continue;
        const V3 v=feet-d.at;
        if(std::abs(v.y)<.01f && std::abs(v.x)<=Mechanism::HalfWidth && std::abs(v.z)<=d.halfLength)
            return d.direction*Mechanism::Speed;
    }
    return 0;
}

float Mechanism::Damage(V3 feet,float time) const
{
    const V3 v=feet-at;
    if(v.y<-.05f || v.y>3 || std::abs(v.x)>2 || std::abs(v.z)>halfLength+.7f) return 0;
    switch(kind) {
    case Device::Acid:
        return v.y<.23f && std::abs(v.x)<=HalfWidth && std::abs(v.z)<=halfLength ? 2.f : 0.f;
    case Device::Saw: {
        const V3 delta=feet+Simulation::BodyOffset-Blade(time);
        const float r=std::max(0.f,std::hypot(delta.x,delta.z)-1.05f);
        return r*r+delta.y*delta.y<=Simulation::BodyRadius*Simulation::BodyRadius ? 100.f : 0.f;
    }
    case Device::Laser:
        return Active(time) && v.y<1.05f && std::abs(v.x)<.96f && std::abs(v.z)<=halfLength ? 100.f : 0.f;
    case Device::Flame:
        return Active(time) && v.y<2.4f && std::abs(v.x)<1.23f && std::abs(v.z)<=halfLength ? 3.f : 0.f;
    case Device::Belt: return 0;
    }
    return 0;
}

// Run only on the authority. Contacts are sampled at the physics substep
// so a fast hook cannot skip a blade. Prediction replays belt motion only.
void Simulation::CheckDevices(float dt,float clock)
{
    if(arena.devices.empty()) return;
    auto damage=[&](V3 feet,float &delay) {
        delay=std::max(0.f,delay-dt);
        float amount=0;
        for(const auto &d:arena.devices) amount=std::max(amount,d.Damage(feet,clock));
        if(amount>=100) return amount;
        if(delay>0 || !amount) return 0.f;
        delay=.35f;
        return amount;
    };
    if(!spectator && !respawn)
        if(float hit=damage(player,hazardDelay)) TakeDamage(hit);
    if(!advanceWorld) return;
    for(int i=0;i<int(bots.size());++i) {
        Bot &b=bots[i];
        if(!b.alive || b.peerId || b.spectator) continue;
        if(float hit=damage(b.pos,b.hazardDelay)) HitBot(i,hit,b.pos+BodyOffset,true);
    }
}

} // namespace ninslash
