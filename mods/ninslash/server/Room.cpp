#include "Room.h"
#include "Protocol.h"
#include <algorithm>
#include "Tuning.h"

namespace ninslash {
namespace {

constexpr float TickTime=1.f/tuning::TickRate;

// Give each user a distinct landing. The first pair starts opposite one
// another; the remaining seats cover the bridge, valley and both flanks.
void Place(Simulation &game,int id)
{
    if(id==1) return;
    constexpr V3 bridge[]={{-3.8f,0,-2.2f},{11,0,4},{-15,0,0},{6,0,19},
                            {28,0,3},{-29,0,8},{-3,0,-15}};
    constexpr V3 plate[]={{0,0,-7},{-8,0,0},{8,0,0},{-10,0,-9},
                           {9,0,-9},{-6,0,6},{6,0,6}};
    static_assert(std::size(bridge)==Room::MaxUsers-1 && std::size(plate)==std::size(bridge));
    V3 p=game.arena.id==ArenaId::DM1 ? bridge[id-2] : plate[id-2];
    if(Generated(game.arena.id)) p=game.arena.landings[id-1];
    p.y=game.arena.SurfaceBelow(p+V3{0,100,0});
    const V3 forward=game.arena.spawn-p;
    game.arena.startYaw=game.yaw=std::atan2(forward.x,-forward.z);
    game.player=game.arena.spawn=p;
}

// Slots remain stable across departures. No hook or pending player action
// can start referring to a different user because someone else left.
Bot Avatar(const Room::Seat &seat,int peer,bool local)
{
    Bot b;
    b.peerId=peer;
    b.kicked=local || !seat.joined;
    b.alive=false;
    if(b.kicked) return b;
    const Simulation &s=seat.game;
    b.spectator=s.spectator;
    b.respawn=s.respawn;
    b.alive=!b.spectator && b.respawn<=0;
    b.pos=s.player;
    b.spawn=s.arena.spawn;
    b.velocity=s.velocity;
    b.chill=s.chill;
    b.yaw=s.yaw;
    b.pitch=s.pitch;
    b.weapon=Weapon(s.weapon);
    b.health=s.health;
    b.armor=s.armor;
    b.doubleJump=s.doubleJump;
    b.typing=seat.typing;
    b.hitFlash=s.hurtFlash;
    b.spawnFlash=seat.spawnFlash;
    b.attackAge=s.attackAge;
    b.stride=s.stride;
    b.hammerFromLeft=s.hammerFromLeft;
    b.hooking=s.hook.Visible();
    b.hookPoint=s.hook.point;
    b.emote=seat.emote;
    return b;
}

} // namespace

Room::Room()
{
    Load(map,true);
}

bool Room::Present(int id) const
{
    return id>=1 && id<=MaxUsers && seats[id].joined;
}

void Room::SetRules(const tuning::Rules &rules)
{
    world.rules=rules;
    for(auto &seat:seats) if(seat.joined) seat.game.rules=rules;
}

void Room::Load(ArenaId id,bool reset)
{
    map=id;
    const auto previous=std::move(world.bots);
    const auto rules=world.rules;
    world.InitWorld(id);
    world.rules=rules;
    if(!reset) {
        for(size_t i=0;i<std::min(previous.size(),world.bots.size());++i) {
            Bot &b=world.bots[i];
            b.kicked=previous[i].kicked;
            b.spectator=previous[i].spectator;
            b.alive=!b.kicked && !b.spectator;
        }
    }
    for(int peer=1;peer<=MaxUsers;++peer) {
        if(!Present(peer)) continue;
        const bool observing=seats[peer].game.spectator;
        const auto pack=seats[peer].game.pack;
        seats[peer]={};
        Join(peer);
        seats[peer].game.Install(pack);
        if(observing) Observe(peer,true);
    }
}

void Room::Join(int id)
{
    if(id<1 || id>MaxUsers || Present(id)) return;
    Seat &seat=seats[id];
    seat.joined=true;
    seat.game=world;
    Place(seat.game,id);
    FillView(id,seat.game);
    seat.game.SyncCamera();
    seat.spawnFlash=.4f;
}

void Room::ReleaseTarget(int index)
{
    for(auto &seat:seats)
        if(seat.joined && seat.game.hook.anchor==index) seat.game.hook.Release();
}

void Room::Leave(int id)
{
    if(!Present(id)) return;
    ReleaseTarget(int(world.bots.size())+id-1);
    seats[id]={};
}

void Room::Observe(int id,bool value)
{
    if(!Present(id)) return;
    Simulation &s=seats[id].game;
    if(s.spectator==value) return;
    s.spectator=value;
    if(!value) {
        Respawn(id);
        return;
    }
    ReleaseTarget(int(world.bots.size())+id-1);
    seats[id].emote=-1;
    seats[id].emoteLeft=0;
    s.spectatorEye=s.camEye;
    s.inputFrame={};
    s.hook={};
    s.velocity={};
    s.respawn=0;
    s.attackAge=100;
    s.SyncCamera();
}

void Room::BotAction(int index,bool kick)
{
    if(index<0 || index>=int(world.bots.size())) return;
    Bot &b=world.bots[index];
    if(b.kicked) return;
    b.kicked=kick;
    b.spectator=!kick;
    b.alive=false;
    b.respawn=0;
    b.velocity={};
    ReleaseTarget(index);
}

void Room::Give(int id)
{
    if(!Present(id)) return;
    Simulation &s=seats[id].game;
    if(s.spectator || s.respawn>0) return;
    s.health=s.armor=10;
    s.GrantAll();
}

void Room::Respawn(int id)
{
    if(!Present(id)) return;
    Simulation &s=seats[id].game;
    if(s.spectator) return;
    ReleaseTarget(int(world.bots.size())+id-1);
    s.hook={};
    s.inputFrame={};
    s.SpawnPlayer();
    s.hurtFlash=s.hitConfirm=0;
    seats[id].spawnFlash=.4f;
    s.SyncCamera();
}

void Room::FillView(int id,Simulation &s) const
{
    s.time=world.time;
    s.pickups=world.pickups;
    s.bots=world.bots;
    for(int peer=1;peer<=MaxUsers;++peer)
        s.bots.push_back(Avatar(seats[peer],peer,peer==id));
}

void Room::CommitView(int id)
{
    const Simulation &s=seats[id].game;
    std::copy_n(s.bots.begin(),world.bots.size(),world.bots.begin());
    world.pickups=s.pickups;
    // Only contact, knockback and damage flow back from a proxy. The
    // owner's own step exclusively controls input, gravity, ammo and time.
    for(int peer=1;peer<=MaxUsers;++peer) {
        if(peer==id || !Present(peer)) continue;
        Simulation &target=seats[peer].game;
        if(target.spectator || target.respawn>0) continue;
        const Bot &b=s.bots[world.bots.size()+peer-1];
        target.player=b.pos;
        target.velocity=b.velocity;
        target.chill=b.chill;
        target.grounded=b.velocity.y<=0 && target.arena.Grounded(b.pos);
        if(b.health>=target.health && b.armor>=target.armor) continue;
        target.hurtFlash=.18f;
        target.armor=b.armor;
        target.health=b.health;
        if(!b.alive) {
            target.respawn=2.2f;
            target.hook={};
            target.SetMessage("RESPAWNING");
            ReleaseTarget(int(world.bots.size())+peer-1);
        }
    }
}

void Room::Tick()
{
    bool first=true;
    uint32_t held=0;
    for(const Seat &seat:seats) {
        const auto &hook=seat.game.hook;
        if(seat.joined && hook.Attached() && hook.anchor>=0 && hook.anchor<32)
            held|=1u<<hook.anchor;
    }
    for(int id=1;id<=MaxUsers;++id) {
        if(!Present(id)) continue;
        Seat &seat=seats[id];
        Simulation &s=seat.game;
        FillView(id,s);
        s.advanceWorld=first;
        s.heldTargets=held;
        const bool dead=s.respawn>0;
        s.Step(TickTime);
        first=false;
        s.inputFrame.keysPressed.fill(false);
        s.inputFrame.mousePressed.fill(false);
        seat.emoteLeft=std::max(0.f,seat.emoteLeft-TickTime);
        if(seat.emoteLeft==0 || s.respawn>0 || s.spectator) seat.emote=-1;
        seat.spawnFlash=dead && !s.respawn ? .4f : std::max(0.f,seat.spawnFlash-TickTime);
        CommitView(id);
    }
    if(!first) world.time+=TickTime;
}

Simulation Room::Snapshot(int id) const
{
    if(!Present(id)) return {};
    Simulation result=seats[id].game;
    FillView(id,result);
    result.advanceWorld=true;
    result.heldTargets=0;
    // Do not feed aggregated render/sound lists back into any simulation.
    for(int peer=1;peer<=MaxUsers;++peer) {
        if(!Present(peer) || peer==id) continue;
        const Simulation &s=seats[peer].game;
        result.shots.insert(result.shots.end(),s.shots.begin(),s.shots.end());
        result.beams.insert(result.beams.end(),s.beams.begin(),s.beams.end());
        result.tracers.insert(result.tracers.end(),s.tracers.begin(),s.tracers.end());
        result.effects.insert(result.effects.end(),s.effects.begin(),s.effects.end());
        result.sounds.insert(result.sounds.end(),s.sounds.begin(),s.sounds.end());
    }
    // Only trim the viewer's copy. Keep nearby projectiles visible even when
    // another seat generated most of the frame, and prefer recent effects.
    const V3 eye=result.spectator ? result.spectatorEye : result.player;
    auto keep=[](auto &items,size_t limit,auto rank) {
        if(items.size()<=limit) return;
        std::nth_element(items.begin(),items.begin()+limit,items.end(),
            [&](const auto &a,const auto &b) { return rank(a)<rank(b); });
        items.resize(limit);
    };
    keep(result.shots,wire::MaxShots,[&](const Projectile &p){ return LenSq(p.pos-eye); });
    keep(result.sounds,wire::MaxSounds,[&](const SoundEvent &s){ return LenSq(s.point-eye); });
    const auto age=[](const auto &event){ return event.age; };
    keep(result.beams,wire::MaxBeams,age);
    keep(result.effects,wire::MaxEffects,age);
    keep(result.tracers,wire::MaxTracers,age);
    result.SyncCamera();
    return result;
}

} // namespace ninslash
