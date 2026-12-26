#include "Room.h"
#include "Tuning.h"

namespace tee {
namespace {

constexpr float TickTime=1.f/tuning::TickRate;

// Seat one uses the local spawn. The remaining seats face that spawn.
void Place(Simulation &game,int id)
{
    if(id==1) return;
    static_assert(std::tuple_size_v<decltype(game.arena.landings)> == Room::MaxUsers-1);
    const V3 p=game.arena.landings[id-2];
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

bool Room::Load(ArenaId id,bool reset)
{
    Simulation next;
    next.InitWorld(id);
    if(!next.arena.error.empty()) return false;
    next.rules=world.rules;
    if(!reset) {
        for(size_t i=0;i<std::min(world.bots.size(),next.bots.size());++i) {
            Bot &b=next.bots[i];
            b.kicked=world.bots[i].kicked;
            b.spectator=world.bots[i].spectator;
            b.alive=!b.kicked && !b.spectator;
        }
    }
    world=std::move(next);
    map=id;
    for(int peer=1;peer<=MaxUsers;++peer) {
        if(!Present(peer)) continue;
        const bool observing=seats[peer].game.spectator;
        seats[peer]={};
        Join(peer);
        if(observing) Observe(peer,true);
    }
    return true;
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
    s.EndNinja();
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
        target.grounded=b.velocity.y<=0 && target.arena.Grounded(b.pos);
        if(b.health>=target.health && b.armor>=target.armor) continue;
        target.hurtFlash=.18f;
        target.armor=b.armor;
        target.health=b.health;
        if(!b.alive) {
            target.EndNinja();
            target.respawn=2.2f;
            target.hook={};
            target.SetMessage(Simulation::Feedback::Respawn);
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
    result.SyncCamera();
    return result;
}

} // namespace tee
