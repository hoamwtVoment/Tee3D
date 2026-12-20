#include "../server/Controller.h"
#include "ControlPacket.h"
#include "Protocol.h"
#include <cstdio>
#include <cstdlib>

namespace {
using namespace tee;
#define CHECK(c) do { if(!(c)) { std::fprintf(stderr,"AimTests line %d: %s\n",__LINE__,#c); std::exit(1); } } while(false)

constexpr float Tick=1.f/tuning::TickRate;
constexpr float Contact=2*Simulation::BodyRadius;

// Start with a known target on the first-person optical axis. The switch
// must keep that same point, not merely stay somewhere inside a large hitbox.
void Sweep(float heightAboveFloor)
{
    for(float zoom:{4.65f,6.75f,11.f}) for(float distance:{Contact,2.f,3.f,5.f,12.f}) {
        for(int degree=heightAboveFloor>0 ? -90 : 0;degree<=90;++degree) {
            Simulation s;
            s.InitWorld();
            s.player={0,heightAboveFloor,0};
            s.bots.resize(1);
            s.firstPerson=true;
            s.cameraDistance=zoom;
            s.yaw=std::remainder(degree*.315f,2*PI);
            const float elevation=degree*PI/180;
            const float flat=std::max(0.f,std::cos(elevation))*distance;
            const float height=std::sin(elevation)*distance;
            s.bots[0].pos=s.player+V3{std::sin(s.yaw)*flat,height,-std::cos(s.yaw)*flat};
            const V3 mark=s.bots[0].pos+s.BodyOffset;
            s.SyncCamera();
            s.pitch=std::atan2(mark.y-s.camEye.y,flat);
            s.SyncCamera();
            CHECK(Len(mark-s.aimPoint)<.001f);
            for(int view:{2,0,1}) {
                s.SetViewMode(view);
                CHECK(Len(mark-s.aimPoint)<.002f);
                CHECK(Dot(Normalize(mark-s.camEye),s.aimDir)>.99999f);
                CHECK(std::abs(Dot(s.CameraUp(),s.aimDir))<.0001f);
                auto shot=s;
                shot.Select(Gun);
                shot.Fire();
                CHECK(shot.shots.size()==1);
                const auto &p=shot.shots[0];
                CHECK(Dot(Normalize(mark-p.pos),Normalize(p.vel))>.99999f);
                shot.UpdateProjectiles(.2f);
                CHECK(shot.bots[0].health==9);
                auto hook=s;
                hook.inputFrame.mouseDown[1]=true;
                hook.PredictMovement(Tick);
                CHECK(Len(hook.hook.direction-Normalize(mark-s.player-s.BodyOffset))<.002f);
            }
        }
    }
}

void VerticalRoom()
{
    for(float sign:{-1.f,1.f}) for(int view:{0,1,2}) for(bool blocked:{false,true}) {
        Room room;
        room.Load(ArenaId::Baseplate,true);
        room.Join(1);
        room.Join(2);
        auto &a=room.seats[1].game;
        auto &b=room.seats[2].game;
        a.player={10,8,0};
        b.player=a.player+V3{0,sign*(blocked ? 5.f : Contact),0};
        if(blocked) {
            const float y=a.player.y+a.BodyOffset.y+sign*2.5f;
            for(auto *s:{&a,&b}) {
                s->arena.id=ArenaId::DM1;
                s->arena.solids={{{7,y-.2f,-3},{13,y+.2f,3}}};
            }
        }
        a.SetViewMode(view);
        a.pitch=sign*PI/2;
        a.inputFrame.keysPressed['2']=true;
        a.inputFrame.mousePressed[0]=true;
        a.inputFrame.mouseDown[1]=true;
        auto offline=room.Snapshot(1);
        auto predicted=offline;
        predicted.PredictMovement(Tick);
        offline.Step(Tick);
        room.Tick();
        CHECK(Len(a.hook.direction-predicted.hook.direction)<.0001f);
        CHECK(Len(a.hook.direction-offline.hook.direction)<.0001f);
        CHECK(sign*a.hook.direction.y>.99999f);
        CHECK(a.shots.size()==1 && offline.shots.size()==1);
        CHECK(Len(a.shots.front().vel-offline.shots.front().vel)<.001f);
        CHECK(sign*Normalize(a.shots.front().vel).y>.9999f);
        for(int i=0;i<3;++i) room.Tick();
        CHECK(a.hook.Attached());
        if(blocked) {
            CHECK(a.hook.anchor==-1 && b.health==10);
            CHECK(std::abs(a.hook.point.y-(8+a.BodyOffset.y+sign*2.3f))<.001f);
        } else {
            CHECK(a.hook.anchor==5 && b.health==9);
        }
    }
}

// Exercise the real client line encoder, room parser and snapshot decoder.
void InputRoundTrip()
{
    for(int view:{0,1,2}) for(float pitch:{-PI/2,-1.570791f,-.43759435f,.67123455f,1.570791f,PI/2}) {
        Controller room({});
        room.SetStartMap(ArenaId::Baseplate);
        CHECK(room.Join()==1);
        wire::ControlsState input;
        input.yaw=2.84159255f;
        input.pitch=pitch;
        input.zoom=7.451234f;
        input.view=view;
        input.slot=2;
        input.down=256;
        input.edge=512;
        room.Command(1,input.Consume()+" 1");
        room.Tick();
        const auto bytes=room.Frame(1);
        wire::Reader reader{std::string_view(bytes).substr(bytes.find('\n')+1)};
        Simulation s;
        wire::Transfer(reader,s);
        uint32_t ack{};
        wire::PredictionState(reader,s,ack);
        CHECK(ack==1 && s.pitch==pitch && s.yaw==input.yaw);
        Simulation local;
        local.InitWorld();
        local.SetViewMode(view);
        local.cameraDistance=input.zoom;
        local.yaw=input.yaw;
        local.pitch=pitch;
        local.inputFrame.keysPressed['2']=true;
        local.inputFrame.mousePressed[0]=local.inputFrame.mouseDown[1]=true;
        local.Step(Tick);
        CHECK(Len(s.hook.direction-local.hook.direction)<.0001f);
        CHECK(s.shots.size()==1 && local.shots.size()==1);
        CHECK(Len(s.shots[0].pos-local.shots[0].pos)<.0001f);
        CHECK(Len(s.shots[0].vel-local.shots[0].vel)<.001f);
    }
}
} // namespace

int main()
{
    Sweep(17);
    Sweep(0);
    VerticalRoom();
    InputRoundTrip();
    std::puts("Aim sweep, vertical contact, walls and wire checks passed");
}
