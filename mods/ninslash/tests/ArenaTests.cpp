#include "Simulation.h"
#include "Tuning.h"

#include <cstdio>
#include <cstdlib>

namespace {
using namespace ninslash;

#define CHECK(condition) do { if(!(condition)) { \
    std::fprintf(stderr,"ArenaTests line %d: %s\n",__LINE__,#condition); std::exit(1); \
} } while(false)

constexpr float Tick=1.f/120;
constexpr float Epsilon=.002f;
constexpr float Height=Simulation::BodyOffset.y+Simulation::BodyRadius;

void CheckPlacement(const Arena &arena,V3 feet,float radius,float height)
{
    CHECK(arena.Grounded(feet));
    CHECK(std::abs(arena.SurfaceBelow(feet)-feet.y)<Epsilon);
    CHECK(std::abs(feet.x)<=arena.halfWidth && std::abs(feet.z)<=arena.halfDepth);
    for(const Terrain &box:arena.solids) {
        if(feet.y>=box.high.y-Epsilon || feet.y+height<=box.low.y+Epsilon) continue;
        CHECK(feet.x+radius<=box.low.x+Epsilon || feet.x-radius>=box.high.x-Epsilon ||
              feet.z+radius<=box.low.z+Epsilon || feet.z-radius>=box.high.z-Epsilon);
    }
}

void GeneratedLayouts()
{
    CHECK(!ValidMap(99999) && !ValidMap(1000000));
    for(int i=0;i<1000;i++) {
        const auto id=ArenaId(100000+(i*7919)%900000);
        Simulation s,copy;
        s.InitWorld(id);
        copy.InitWorld(id);
        const auto &a=s.arena;
        const auto &blocks=a.solids;
        CHECK(a.devices.size()==12 && copy.arena.devices.size()==a.devices.size());
        std::array<int,5> counts{};
        for(size_t j=0;j<a.devices.size();++j) {
            const auto &d=a.devices[j];
            const auto &other=copy.arena.devices[j];
            CHECK(d.kind==other.kind && !Len(d.at-other.at) && d.phase==other.phase);
            ++counts[int(d.kind)];
            if(Mirrored(id)) {
                const auto &pair=a.devices[j^1];
                CHECK(pair.kind==d.kind && pair.phase==d.phase && pair.at.x==-d.at.x &&
                      pair.at.z==d.at.z && pair.at.y==d.at.y && pair.direction==d.direction);
            }
            for(float sign:{-1.f,1.f}) CHECK(a.Grounded(d.at+V3{0,0,sign*d.halfLength}));
            auto safe=[&](V3 p){
                const V3 delta=p-d.at;
                CHECK(std::abs(delta.y)>3 || std::abs(delta.x)>2 || std::abs(delta.z)>d.halfLength+1);
            };
            for(auto p:a.landings) safe(p);
            for(auto &bot:s.bots) safe(bot.pos);
            for(auto &item:s.pickups) safe(item.pos);
        }
        for(int n:counts) CHECK(n>=2);
        CHECK(blocks.size()==copy.arena.solids.size() && blocks.size()>=30);
        CHECK(s.bots.size()==4 && s.pickups.size()<=64 && s.pickups.size()>=30);
        for(V3 p:a.landings) CheckPlacement(a,p,Simulation::BodyRadius,Height);
        for(auto &b:s.bots) CheckPlacement(a,b.pos,Simulation::BodyRadius,Height);
        for(auto &item:s.pickups) {
            CheckPlacement(a,item.pos,.65f,Height);
            if(Mirrored(id)) CHECK(std::any_of(s.pickups.begin(),s.pickups.end(),[&](Pickup other){
                other.pos.x=-other.pos.x;
                return other.weapon==item.weapon && other.type==item.type && Len(other.pos-item.pos)<Epsilon;
            }));
        }
        // Flood the actual top faces, requiring touching edges and a short hop.
        std::vector<bool> reached(blocks.size());
        reached[1]=true;
        bool changed=true;
        while(changed) {
            changed=false;
            for(size_t j=1;j<blocks.size();j++) if(reached[j]) {
                const auto &b=blocks[j];
                for(size_t k=1;k<blocks.size();k++) if(!reached[k]) {
                    const auto &c=blocks[k];
                    const float x=std::min(b.high.x,c.high.x)-std::max(b.low.x,c.low.x);
                    const float z=std::min(b.high.z,c.high.z)-std::max(b.low.z,c.low.z);
                    if(x>=0 && z>=0 && x+z>=3 && std::abs(b.high.y-c.high.y)<=2)
                        changed=reached[k]=true;
                }
            }
        }
        for(size_t j=1;j<blocks.size();j++) {
            CHECK(reached[j]);
            const auto &b=blocks[j], &c=copy.arena.solids[j];
            CHECK(Len(b.high-c.high)==0 && Len(b.low-c.low)==0);
            if(Mirrored(id)) CHECK(std::any_of(blocks.begin(),blocks.end(),[&](Terrain t){
                const float x=-t.high.x;
                t.high.x=-t.low.x;
                t.low.x=x;
                return Len(b.high-t.high)==0 && Len(b.low-t.low)==0;
            }));
        }
    }
}

void LayoutAndRespawn()
{
    Simulation s;
    s.InitWorld(ArenaId::DM1);
    CHECK(s.arena.id==ArenaId::DM1 && !s.arena.solids.empty());
    CHECK(s.player.y>0 && Len(s.player-s.arena.spawn)<Epsilon);
    CheckPlacement(s.arena,s.player,s.BodyRadius,Height);
    CHECK(!s.bots.empty());
    for(const Bot &b:s.bots) {
        CHECK(b.alive && Len(b.pos-b.spawn)<Epsilon);
        CheckPlacement(s.arena,b.pos,s.BodyRadius,Height);
    }
    int hearts=0,armor=0,spread=0,lob=0;
    for(const Pickup &p:s.pickups) {
        CheckPlacement(s.arena,p.pos,.4f,1.5f);
        if(p.type==PickupType::HealthItem) ++hearts;
        else if(p.type==PickupType::ArmorItem) ++armor;
        else if(p.weapon==Shotgun) ++spread;
        else if(p.weapon==Grenade) ++lob;
    }
    CHECK(hearts==10 && armor==9 && spread==2 && lob==2);
    for(int i=0;i<120;++i) s.Step(Tick);
    CHECK(s.grounded && Len(s.player-s.arena.spawn)<Epsilon);
    for(const Bot &b:s.bots) CHECK(Len(b.pos-b.spawn)<Epsilon);

    // Neither respawn path may fall back to the old baseplate origin.
    Bot &b=s.bots.front();
    b.alive=false;
    b.pos=s.player={};
    s.health=b.health=0;
    b.respawn=s.respawn=3*Tick;
    for(int i=0;i<4;++i) s.Step(Tick);
    CHECK(s.health==10 && s.grounded && Len(s.player-s.arena.spawn)<Epsilon);
    CHECK(b.alive && b.health==10 && Len(b.pos-b.spawn)<Epsilon);
    s.InitWorld(ArenaId::Baseplate);
    CHECK(s.arena.id==ArenaId::Baseplate && Len(s.player)<Epsilon);
    CHECK(s.arena.Grounded({}) && s.arena.SurfaceBelow({0,50,0})==0);
}

void BridgeMovement(int hz)
{
    Simulation s;
    s.InitWorld(ArenaId::DM1);
    s.yaw=0;
    const V3 start=s.player;
    const float dt=1.f/hz;
    s.inputFrame.keysDown['W']=true;
    for(int i=0;i<hz/10;++i) s.Step(dt);
    CHECK(s.grounded && s.player.z<start.z-.5f && std::abs(s.player.y-start.y)<Epsilon);
    s.inputFrame={};
    for(int i=0;i<hz/2;++i) s.Step(dt);
    s.inputFrame.keysPressed[VK_SPACE]=true;
    s.Step(dt);
    CHECK(!s.grounded && s.velocity.y>0 && s.player.y>start.y);
    s.inputFrame={};
    for(int i=0;i<hz*2;++i) s.Step(dt);
    CHECK(s.grounded && s.doubleJump && std::abs(s.player.y-start.y)<Epsilon);

    // The spawn bridge and lower path share X/Z. Falling under the bridge
    // must select the lower surface; jumping there must hit the underside.
    s.player=start-V3{0,4,0};
    s.grounded=false;
    const float lower=s.arena.SurfaceBelow(s.player);
    CHECK(lower>0 && lower<s.player.y && !s.arena.Grounded(s.player));
    for(int i=0;i<hz;++i) s.Step(dt);
    CHECK(s.grounded && std::abs(s.player.y-lower)<Epsilon);
    float clearance=20;
    V3 normal{};
    CHECK(s.arena.Cast(s.player+s.BodyOffset,{0,1,0},clearance,normal));
    CHECK(normal.y<-.99f);
    const float ceiling=lower+s.BodyOffset.y+clearance;
    float peak=lower;
    s.inputFrame.keysPressed[VK_SPACE]=true;
    for(int i=0;i<hz;++i) {
        s.Step(dt);
        s.inputFrame={};
        peak=std::max(peak,s.player.y);
    }
    CHECK(std::abs(peak+Height-ceiling)<.10f);
    CHECK(s.grounded && std::abs(s.player.y-lower)<Epsilon);

    // The lower path ends in Z, not just in X like the original 2D map.
    s.inputFrame.keysDown['W']=true;
    for(int i=0;i<hz/3;++i) s.Step(dt);
    CHECK(!s.grounded && s.player.y<lower);
    float distance=10;
    CHECK(s.arena.Cast({s.player.x,lower-1,s.player.z},{0,0,1},distance,normal));
    CHECK(normal.z<-.99f && distance>0);
}

void ValleyWall()
{
    Simulation s;
    s.InitWorld(ArenaId::DM1);
    s.player={2,0,0};
    s.firstPerson=true;
    s.yaw=-PI/2;
    s.pitch=0;
    s.SyncCamera();
    float distance=2;
    V3 normal{};
    CHECK(!s.arena.Cast(s.player+s.BodyOffset,{-1,0,0},distance,normal));
    distance=15;
    CHECK(s.arena.Cast(s.player+s.BodyOffset,{-1,0,0},distance,normal));
    CHECK(normal.x>.99f && distance>2 && distance<15);
    const float wall=s.player.x-distance;
    CHECK(std::abs(s.aimPoint.x-wall)<Epsilon);
    float padded=15;
    CHECK(s.arena.Cast(s.player+s.BodyOffset,{-1,0,0},padded,normal,.2f));
    CHECK(std::abs(padded+.2f-distance)<Epsilon);

    s.inputFrame.mouseDown[1]=true;
    for(int i=0;i<30 && !s.hook.Attached();++i) s.Step(Tick);
    CHECK(s.hook.Attached() && s.hook.anchor<0);
    CHECK(std::abs(s.hook.point.x-wall)<Epsilon && s.hook.point.y>0);
    s.inputFrame={};
    s.inputFrame.keysDown['W']=true;
    for(int i=0;i<90;++i) s.Step(Tick);
    CHECK(s.grounded && std::abs(s.player.x-wall-s.BodyRadius)<Epsilon);
}

void SideReflection()
{
    Simulation s;
    s.InitWorld(ArenaId::DM1);
    s.player={2,0,0};
    s.firstPerson=true;
    s.yaw=-PI/2+.24f;
    s.pitch=0;
    s.SyncCamera();
    s.GrantAll();
    s.Select(Rifle);
    s.Fire();
    CHECK(s.beams.size()==1 && s.beams.front().reflects);
    const Beam in=s.beams.front();
    CHECK(in.normal.x>.99f && in.b.y>0 && Len(in.b-s.aimPoint)<Epsilon);
    s.UpdateProjectiles(tuning::BounceTime+.01f);
    CHECK(s.beams.size()==2 && !s.beams.back().reflects);
    const Beam out=s.beams.back();
    CHECK(Len(in.b-out.a)<.02f && out.b.x>out.a.x+1);
    const V3 d=Normalize(in.b-in.a);
    CHECK(Len(Normalize(out.b-out.a)-V3{-d.x,d.y,d.z})<Epsilon);

    // A target in the central alcove must not be hit through its west wall.
    s.bots.resize(1);
    s.bots[0].pos={-3.84f,16.24f,1};
    const V3 center=s.bots[0].pos+s.BodyOffset;
    s.shots.push_back({center-V3{8,0,0},{34,0,0},0,1,0,Gun});
    s.UpdateProjectiles(.3f);
    CHECK(s.shots.empty() && s.bots[0].health==10);
}
} // namespace

int main()
{
    GeneratedLayouts();
    LayoutAndRespawn();
    for(int hz:{30,120}) BridgeMovement(hz);
    ValleyWall();
    SideReflection();
    std::puts("DM1 arena checks passed");
}
