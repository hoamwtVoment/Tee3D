#include "../server/Room.h"
#include "Protocol.h"
#include <cstdio>
#include <cstdlib>

namespace {
using namespace ninslash;

#define CHECK(condition) do { if(!(condition)) { \
    std::fprintf(stderr,"RoomTests line %d: %s\n",__LINE__,#condition); std::exit(1); \
} } while(false)

constexpr int Slot(int id) { return 4+id-1; }

void Advance(Room &room,int count)
{
    for(int i=0;i<count;++i) room.Tick();
}

void HazardAuthority()
{
    Room room;
    room.Load(ArenaId(764159),true);
    for(int i=1;i<=8;i++) room.Join(i);
    for(int id:{1,8}) {
        auto &s=room.seats[id].game;
        for(const auto &d:s.arena.devices) if(d.kind==Device::Acid && (d.at.x>0)==(id==1)) s.player=d.at;
    }
    Advance(room,3);
    for(int id:{1,8}) CHECK(room.seats[id].game.health==8);
}

void Roster()
{
    Room room;
    room.Join(0);
    room.Join(Room::MaxUsers+1);
    CHECK(!room.seats[0].joined);
    for(int i=1;i<=Room::MaxUsers;++i) room.Join(i);
    Advance(room,10);
    const Simulation first=room.Snapshot(1);
    CHECK(first.arena.id==ArenaId::DM1 && first.bots.size()==Slot(Room::MaxUsers)+1);
    for(int i=1;i<=Room::MaxUsers;++i) {
        const auto &s=room.seats[i].game;
        CHECK(s.grounded && Len(s.player-s.arena.spawn)<.001f);
        CHECK(first.bots[Slot(i)].peerId==i && first.bots[Slot(i)].kicked==(i==1));
        CHECK(first.bots[Slot(i)].alive==(i!=1));
        CHECK(std::abs(first.time-s.time)<.0001f);
    }
    room.Observe(2,true);
    room.BotAction(0,true);
    room.BotAction(1,false);
    room.Leave(3);
    room.Load(ArenaId::Baseplate,false);
    Advance(room,160);
    const Simulation s=room.Snapshot(8);
    CHECK(s.bots[0].kicked && !s.bots[0].alive);
    CHECK(s.bots[1].spectator && !s.bots[1].alive && !s.bots[1].kicked);
    CHECK(s.bots[Slot(2)].spectator && !s.bots[Slot(2)].alive);
    CHECK(s.bots[Slot(3)].kicked && !s.bots[Slot(3)].alive);
    CHECK(s.bots[Slot(4)].peerId==4 && s.bots[Slot(4)].alive);
    room.Observe(2,false);
    room.Load(ArenaId::DM1,true);
    CHECK(room.Snapshot(2).bots[0].alive && room.Snapshot(2).bots[1].alive);
    CHECK(!room.seats[2].game.spectator && !room.seats[3].joined);
}

void SharedClock()
{
    Room single,group;
    for(Room *room:{&single,&group}) {
        room->Load(ArenaId::Baseplate,true);
        room->Join(1);
        auto &s=room->seats[1].game;
        s.player=s.pickups[0].pos;
        s.shots.push_back({{0,1,-11},{},0,.01f,0,Grenade,true});
    }
    for(int id=2;id<=Room::MaxUsers;++id) {
        group.Join(id);
        group.Observe(id,true);
    }
    Advance(single,21);
    Advance(group,21);
    const auto a=single.Snapshot(1), b=group.Snapshot(4);
    CHECK(!b.pickups[0].visible && std::abs(b.pickups[0].timer-9.6f)<.001f);
    CHECK(std::abs(a.time-.42f)<.0001f && a.time==b.time);
    CHECK(b.bots[0].health<10 && Len(b.bots[0].pos-b.bots[0].spawn)>.1f);
    CHECK(Len(a.bots[0].pos-b.bots[0].pos)<.0001f);
    CHECK(Len(a.bots[0].velocity-b.bots[0].velocity)<.0001f);
    CHECK(a.effects.size()==b.effects.size() && !a.effects.empty());
    group.Leave(1);
    Advance(group,10);
    CHECK(std::abs(group.Snapshot(6).pickups[0].timer-9.4f)<.001f);
}

void RemoteDamage()
{
    Room room;
    room.Load(ArenaId::Baseplate,true);
    room.Join(1);
    room.Join(2);
    auto &a=room.seats[1].game;
    auto &b=room.seats[2].game;
    room.Give(2);
    room.Give(1);
    a.firstPerson=true;
    a.pitch=0;
    a.inputFrame.keysPressed['5']=true;
    a.inputFrame.mousePressed[0]=true;
    room.Tick();
    CHECK(a.weapon==Rifle && a.ammo[Rifle]==9);
    CHECK(!a.inputFrame.keysPressed['5'] && !a.inputFrame.mousePressed[0]);
    CHECK(b.armor==6 && b.health==9 && b.hurtFlash>0);
    const auto snap=room.Snapshot(2);
    CHECK(snap.beams.size()==1 && !snap.sounds.empty());
    CHECK(b.beams.empty() && room.Snapshot(2).beams.size()==1);
    Advance(room,36);
    CHECK(b.armor==6 && b.health==9);
    for(int i=0;i<3;++i) {
        a.inputFrame.mousePressed[0]=true;
        room.Tick();
        if(i==0) CHECK(b.health==8 && b.armor==2);
        if(i==1) CHECK(b.health==5 && b.armor==0);
        if(i<2) Advance(room,36);
    }
    CHECK(b.respawn>2 && b.health==0 && a.kills==1);
    CHECK(!room.Snapshot(1).bots[Slot(2)].alive);
    Advance(room,112);
    CHECK(b.respawn==0 && b.health==10 && b.armor==0 && a.kills==1);
    CHECK(b.ammo==Simulation::SpawnAmmo && b.weapon==Hammer);
    CHECK(Len(b.player-b.arena.spawn)<.001f && room.Snapshot(1).bots[Slot(2)].alive);
}

void HookAndControls()
{
    Room room;
    room.Load(ArenaId::Baseplate,true);
    room.Join(1);
    room.Join(2);
    auto &a=room.seats[1].game;
    auto &b=room.seats[2].game;
    b.firstPerson=true;
    b.pitch=0;
    b.inputFrame.mouseDown[1]=true;
    Advance(room,12);
    CHECK(b.hook.Attached() && b.hook.anchor==Slot(1));
    CHECK(a.player.z<-.05f && room.Snapshot(1).bots[Slot(2)].hooking);
    room.Leave(1);
    CHECK(!b.hook.Attached() && b.hook.anchor==-1);
    room.Join(1);
    CHECK(!b.hook.Attached() && a.kills==0 && a.armor==0);
    b.inputFrame={};
    room.seats[1].emote=3;
    room.seats[1].emoteLeft=.05f;
    a.inputFrame.keysPressed[VK_SPACE]=true;
    a.inputFrame.keysDown['D']=true;
    room.Tick();
    CHECK(room.Snapshot(2).bots[Slot(1)].emote==3);
    Advance(room,3);
    CHECK(a.doubleJump && !a.grounded && a.player.x>0 && a.player.y>0);
    CHECK(room.Snapshot(2).bots[Slot(1)].emote==-1);
    room.Respawn(1);
    CHECK(Len(a.player-a.arena.spawn)<.001f);
    a.player=b.player+V3{1.3f,0,0};
    room.Tick();
    CHECK(Len(a.player-b.player)>=Simulation::BodyRadius*2-.001f);
}

void SnapshotBudgets()
{
    Room room;
    for(int i=1;i<=Room::MaxUsers;++i) {
        room.Join(i);
        auto &s=room.seats[i].game;
        s.shots.resize(wire::MaxShots/Room::MaxUsers+1);
        for(auto &p:s.shots) p.pos={100,100,100};
        s.beams.resize(wire::MaxBeams/Room::MaxUsers+1);
        s.effects.resize(wire::MaxEffects/Room::MaxUsers+1);
        s.sounds.resize(wire::MaxSounds/Room::MaxUsers+1);
        s.tracers.resize(wire::MaxTracers/Room::MaxUsers+1);
    }
    auto &last=room.seats[Room::MaxUsers].game;
    last.shots.back().pos=room.seats[1].game.player;
    auto view=room.Snapshot(1);
    wire::Writer writer;
    wire::Transfer(writer,view);
    wire::SocialState(writer,view);
    CHECK(writer.data.size()<65536);
    Simulation decoded;
    wire::Reader reader{writer.data};
    wire::Transfer(reader,decoded);
    wire::SocialState(reader,decoded);
    CHECK(reader.data.empty());
    CHECK(decoded.shots.size()==wire::MaxShots && decoded.beams.size()==wire::MaxBeams);
    CHECK(decoded.effects.size()==wire::MaxEffects && decoded.sounds.size()==wire::MaxSounds);
    CHECK(decoded.tracers.size()==wire::MaxTracers);
    bool nearby=false;
    for(const auto &p:decoded.shots) if(LenSq(p.pos-decoded.player)==0) nearby=true;
    CHECK(nearby && last.shots.size()==wire::MaxShots/Room::MaxUsers+1);
    CHECK(room.seats[1].game.tracers.size()==wire::MaxTracers/Room::MaxUsers+1);
}

void NetworkFrames()
{
    Room room;
    for(int id=1;id<=Room::MaxUsers;++id) room.Join(id);
    for(int tick=0;tick<250;++tick) {
        for(int id=1;id<=Room::MaxUsers;++id) {
            auto &s=room.seats[id].game;
            auto &keys=s.inputFrame;
            keys.keysPressed[WeaponKeys[id%WeaponCount]]=tick==0;
            keys.keysDown['W']=tick%100<50;
            keys.keysPressed[VK_SPACE]=tick%65==id;
            keys.mouseDown[0]=true;
            keys.mouseDown[1]=tick%80<30;
            s.yaw=std::remainder(s.yaw+.01f,2*PI);
        }
        room.Tick();
        const int id=1+tick%Room::MaxUsers;
        auto src=room.Snapshot(id);
        wire::Writer writer;
        wire::Transfer(writer,src);
        Simulation dst;
        wire::Reader reader{writer.data};
        wire::Transfer(reader,dst);
        CHECK(reader.data.empty() && dst.time==src.time);
        CHECK(dst.bots.size()==Slot(Room::MaxUsers)+1 && dst.bots[Slot(id)].kicked);
        CHECK(dst.shots.size()==src.shots.size() && dst.sounds.size()==src.sounds.size());
        CHECK(dst.effects.size()==src.effects.size() && dst.beams.size()==src.beams.size());
        for(int peer=1;peer<=Room::MaxUsers;++peer) {
            if(peer==id) continue;
            const auto &s=room.seats[peer].game;
            const auto &avatar=dst.bots[Slot(peer)];
            CHECK(avatar.peerId==peer && !avatar.kicked);
            CHECK(LenSq(avatar.pos-s.player)==0 && avatar.yaw==s.yaw && avatar.weapon==s.weapon);
        }
    }
}
}

int main()
{
    HazardAuthority();
    Roster();
    SharedClock();
    RemoteDamage();
    HookAndControls();
    SnapshotBudgets();
    NetworkFrames();
    std::puts("Room simulation checks passed");
}
