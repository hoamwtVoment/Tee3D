#include "Simulation.h"
#include "Tuning.h"

namespace tee {
namespace {

struct Ball {
    V3 &p, &v;
};

void Separate(Ball a,Ball b,const Arena &arena)
{
    constexpr float diameter=2*Simulation::BodyRadius;
    const V3 delta=a.p-b.p;
    if(LenSq(delta)>=diameter*diameter) return;
    const float distance=Len(delta);
    V3 n=distance>.0001f ? delta/distance : V3{1,0,0};
    // A perfectly vertical stack has no preferred downhill direction. Give
    // the upper sphere a slight sideways escape rather than a flat platform.
    const float offset=std::hypot(n.x,n.z);
    if(offset<.16f) {
        V3 roll=offset>.0001f ? V3{n.x,0,n.z}/offset : V3{1,0,0};
        n=Normalize(roll*.16f+V3{0,n.y,0});
    }

    // Equal mass, except that a grounded ball can't absorb any further
    // downward displacement. Never turn the contact into a jump surface.
    V3 pushA=n, pushB=n;
    if(n.y<0 && arena.Grounded(a.p)) pushA.y=0;
    if(n.y>0 && arena.Grounded(b.p)) pushB.y=0;
    const float invMass=1.f/Dot(n,pushA+pushB);
    const float gap=(diameter-distance)*invMass;
    a.p+=pushA*gap;
    b.p+=-pushB*gap;
    const float approach=Dot(b.v-a.v,n);
    if(approach>0) {
        const float rebound=approach>3.f ? .10f*(1-std::abs(n.y)) : 0.f;
        const float impulse=approach*(1+rebound)*invMass;
        a.v+=pushA*impulse;
        b.v+=-pushB*impulse;
    }
}

} // namespace

void Simulation::MoveTargets(float dt)
{
    if(!advanceWorld) return;
    for(size_t i=0;i<bots.size();++i) {
        Bot &b=bots[i];
        if(!b.alive || b.peerId) continue;
        const bool tethered=(hook.Attached() && hook.anchor==int(i)) ||
                            (i<32 && (heldTargets & (1u<<i)));
        const bool onPlate=b.velocity.y<=0 && arena.Grounded(b.pos);
        if(onPlate && LenSq(b.velocity)==0) continue;
        const float damping=tethered ? 1.f : rules.Retention(onPlate,dt);
        b.velocity.x*=damping;
        b.velocity.z*=damping;
        if(!onPlate) b.velocity.y-=rules.gravity*tuning::AccelUnit*dt;
        b.pos+=tuning::Displacement(b.velocity,dt);
        if(LenSq(b.velocity)<.00015f) b.velocity={};
    }
}

void Simulation::ResolveBodies()
{
    const bool local=!spectator && respawn<=0;
    // A later seat must not push an earlier seat back mid-dash.
    auto dashing=[](const Bot &b) {
        return b.weapon==Ninja && b.attackAge<NinjaState::Dash-.00001f;
    };
    // A chained group needs multiple passes to propagate contact instead
    // of projecting the first character through its next neighbour.
    for(int pass=0;rules.playerCollision && pass<8;++pass) {
        if(local) arena.Constrain(player,velocity);
        for(int i=0;i<int(bots.size());++i) {
            Bot &b=bots[i];
            if(!b.alive || dashing(b)) continue;
            const Ball ball{b.pos,b.velocity};
            arena.Constrain(b.pos,b.velocity);
            if(local && ninja.dash<=0) Separate({player,velocity},ball,arena);
            for(int j=0;j<i;++j) {
                Bot &other=bots[j];
                if(other.alive && !dashing(other)) Separate({other.pos,other.velocity},ball,arena);
            }
        }
    }
    for(auto &b:bots)
        if(b.alive) arena.Constrain(b.pos,b.velocity);
    if(!local) return;
    arena.Constrain(player,velocity);
    grounded=arena.Grounded(player) && velocity.y<=0;
    if(grounded) doubleJump=true;
}

} // namespace tee
