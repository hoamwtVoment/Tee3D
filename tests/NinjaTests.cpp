#include "../server/Room.h"
#include "Protocol.h"
#include <cstdio>
#include <cstdlib>

namespace {
using namespace tee;
constexpr float Tick=1.f/tuning::TickRate;
#define CHECK(x) do { if(!(x)) { std::fprintf(stderr,"NinjaTests:%d: %s\n",__LINE__,#x); std::exit(1); } } while(false)

void PickupTimer()
{
    Simulation s;
    s.InitWorld(ArenaId::DM1);
    CHECK(!s.pickups.empty());
    auto &item=s.pickups.back();
    CHECK(item.weapon==Ninja && !item.visible && item.timer==90);
    s.Select(Gun);
    item.timer=Tick;
    s.player=item.pos;
    s.Step(Tick);
    CHECK(item.visible && !s.Owns(Ninja));
    s.Step(Tick);
    CHECK(!item.visible && item.timer==90 && s.weapon==Ninja && s.ninja.remaining==15);
    s.GrantAll();
    s.Select(Rifle);
    CHECK(s.weapon==Ninja && s.Owns(Ninja));
    s.Step(Tick);
    s.GiveNinja();
    CHECK(s.ninja.remaining==15 && s.ninja.previous==Gun);
    for(int i=0;i<749;++i) s.Step(Tick);
    CHECK(s.weapon==Ninja);
    s.Step(Tick);
    CHECK(!s.Owns(Ninja) && s.weapon==Gun);
}

void Dash()
{
    Simulation s;
    s.InitWorld();
    s.bots.resize(2);
    s.bots[0].pos={0,0,-4};
    s.bots[1].pos={0,0,-11};
    s.velocity={3,0,0};
    s.pitch=0;
    s.GiveNinja();
    s.inputFrame.mouseDown[0]=s.inputFrame.mousePressed[0]=true;
    int swings=0,hits=0;
    Simulation predicted=s;
    for(int i=0;i<9;++i) {
        s.Step(Tick);
        for(auto &event:s.sounds) {
            CHECK(event.cue!=Cue::Swing && event.cue!=Cue::HammerHit);
            swings+=event.cue==Cue::NinjaAttack;
            hits+=event.cue==Cue::NinjaHit;
        }
        predicted.PredictMovement(Tick);
        CHECK(Len(s.player-predicted.player)<.001f);
        s.inputFrame.mousePressed[0]=predicted.inputFrame.mousePressed[0]=false;
        s.yaw=predicted.yaw=1;
        if(i<8) CHECK(s.ninja.dash>0);
    }
    CHECK(swings==1 && hits==2);
    CHECK(!s.ninja.dash && std::abs(Len(s.velocity)-3)<.001f);
    CHECK(std::abs(s.player.z+450*tuning::UnitsPerPixel)<.1f);
    for(auto &b:s.bots) CHECK(b.health==1 && b.velocity.y>0);
    for(auto &b:predicted.bots) CHECK(b.health==10);
    for(int i=0;i<39;++i) s.Step(Tick);
    CHECK(!s.fireCooldown && !s.ninja.dash);
    s.pitch=PI/2;
    s.inputFrame.mousePressed[0]=true;
    s.Step(Tick);
    CHECK(s.ninja.direction.y>.999f && s.player.y>2);
    s.SpawnPlayer();
    CHECK(!s.ninja.dash && !s.Owns(Ninja));
}

void Wall()
{
    Simulation s;
    s.InitWorld();
    s.bots.resize(1);
    s.bots[0].pos={0,0,-5};
    s.arena.solids.push_back({{-25,0,-4},{25,8,-3.95f}});
    s.GiveNinja();
    s.pitch=0;
    s.yaw=.22f;
    s.Fire();
    for(int i=0;i<9;++i) s.Step(Tick);
    CHECK(s.player.z>=-3.96f+s.BodyRadius && s.player.x>3 && s.bots[0].health==10);
}

void Multiplayer()
{
    Room room;
    CHECK(room.Load(ArenaId::Baseplate,true));
    room.Join(1);
    room.Join(2);
    auto &a=room.seats[1].game;
    a.GiveNinja();
    a.pitch=0;
    a.inputFrame.mousePressed[0]=true;
    room.Tick();
    auto snapshot=room.Snapshot(1);
    wire::Writer writer;
    wire::Transfer(writer,snapshot);
    wire::Reader reader{writer.data};
    Simulation client;
    client.InitWorld();
    wire::Transfer(reader,client);
    CHECK(reader.data.empty() && client.Owns(Ninja) && client.ninja.dash>0);
    for(int i=0;i<8;++i) {
        client.PredictMovement(Tick);
        room.Tick();
        CHECK(Len(a.player-client.player)<.001f);
    }
    CHECK(room.seats[2].game.health==1);
    room.Observe(1,true);
    CHECK(!a.Owns(Ninja));
}
}

int main()
{
    PickupTimer();
    Dash();
    Wall();
    Multiplayer();
}
