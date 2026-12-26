#include "Simulation.h"

namespace tee {

void Simulation::GiveNinja()
{
    if(spectator || respawn>0 || !allowNinja) return;
    if(weapon!=Ninja) {
        ninja.previous=weapon;
        weapon=Ninja;
        fireCooldown=0;
        attackAge=100;
    }
    ammo[Ninja]=-1;
    ninja.remaining=NinjaState::Duration;
    Sound(Cue::NinjaPickup,player+BodyOffset);
}

void Simulation::EndNinja()
{
    if(weapon==Ninja) {
        if(ninja.dash>0) velocity=ninja.direction*ninja.speed;
        weapon=Owns(ninja.previous) && ninja.previous!=Ninja ? ninja.previous : Hammer;
        attackAge=100;
        fireCooldown=0;
    }
    ammo[Ninja]=Missing;
    ninja={};
}

void Simulation::BeginDash()
{
    SyncCamera();
    ninja.direction=WorldAim();
    ninja.speed=Len(velocity);
    ninja.hits=0;
    ninja.dash=NinjaState::Dash;
    hook={};
    fireCooldown=NinjaState::Delay;
    attackAge=0;
    Sound(Cue::NinjaAttack,player+BodyOffset);
}

void Simulation::NinjaTick(float dt,bool predict)
{
    if(weapon==Ninja) {
        ninja.remaining-=dt;
        if(ninja.remaining<.0002f) EndNinja();
        else {
            if(predict) {
                fireCooldown=std::max(0.f,fireCooldown-dt);
                attackAge+=dt;
            }
            if(inputFrame.mousePressed[0] && fireCooldown<=.00001f) BeginDash();
            if(ninja.dash>0) {
                DashStep(dt,predict);
                return;
            }
        }
    }
    MovePlayer(dt);
}

void Simulation::DashStep(float dt,bool predict)
{
    // Subdivide by distance, not display refresh. The same hull and map
    // constraints apply as during walking, but a dash passes through actors.
    constexpr float speed=50*tuning::SpeedUnit;
    const float duration=std::min(dt,ninja.dash);
    const int steps=std::max(1,int(std::ceil(duration*speed/.22f)));
    const float step=duration/steps;
    velocity={};
    for(int i=0;i<steps;++i) {
        MoveTargets(step);
        player+=ninja.direction*(speed*step);
        ResolveBodies();
        if(!predict) {
            for(size_t j=0;j<bots.size() && j<32;++j) {
                auto &b=bots[j];
                const uint32_t bit=1u<<j;
                if(!b.alive || (ninja.hits&bit)) continue;
                const V3 delta=b.pos-player;
                float distance=Len(delta);
                if(distance>56*tuning::UnitsPerPixel) continue;
                V3 normal{};
                if(distance>.001f && arena.Cast(player+BodyOffset,delta/distance,distance,normal)) continue;
                ninja.hits|=bit;
                Sound(Cue::NinjaHit,b.pos+BodyOffset);
                HitBot(int(j),9,b.pos+BodyOffset,Ninja);
                if(b.alive) b.velocity.y+=10*tuning::SpeedUnit;
            }
        }
        ninja.dash-=step;
        if(ninja.dash<.00001f) {
            ninja.dash=0;
            velocity=ninja.direction*ninja.speed;
            const float left=dt-(i+1)*step;
            if(left>.00001f) MovePlayer(left);
            return;
        }
    }
}

} // namespace tee
