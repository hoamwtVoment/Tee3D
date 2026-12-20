#include "Simulation.h"
#include "Tuning.h"

#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace {
using namespace tee;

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

void FileCatalog()
{
    namespace fs=std::filesystem;
    const auto &installed=ArenaMaps();
    if(!installed.error.empty()) std::fprintf(stderr,"%s\n",installed.error.c_str());
    CHECK(installed.error.empty() && installed.entries.size()>=2);
    CHECK(installed.Find("Dm1")==installed.Find(ArenaId::DM1));
    CHECK(installed.Find("0")==installed.Find("baseplate"));
    const auto stamp=std::chrono::steady_clock::now().time_since_epoch().count();
    const auto dir=fs::temp_directory_path()/("tee3d-arenas-"+std::to_string(stamp));
    CHECK(!ArenaCatalog(dir).error.empty());
    CHECK(fs::create_directory(dir));
    auto write=[&](const char *filename,const std::string &body,bool crlf=false) {
        uint32_t hash=2166136261u;
        for(unsigned char c:body) hash=(hash^c)*16777619u;
        std::ostringstream full;
        full<<"T3MAP 1\nchecksum "<<std::hex<<std::setfill('0')<<std::setw(8)<<hash<<"\n"<<body;
        std::ofstream out(dir/filename,std::ios::binary);
        for(char c:full.str()) {
            if(crlf && c=='\n') out.put('\r');
            out.put(c);
        }
        out.close();
        CHECK(out);
    };
    const std::string fields=
        "bounds 10 10\nspawn 0 0 0 0 0\nlanding 0 4\nlanding 0 -4\nlanding -4 0\n"
        "landing 4 0\nlanding 8 -8\nlanding -8 8\nlanding 8 8\n";
    const std::string island=fields+"solid -11 -1 -11 11 0 11\n";
    write("b.map","id 0\nname Baseplate\n"+fields);
    CHECK(ArenaCatalog(dir).error.find("DM1")!=std::string::npos);
    write("z.map","id 1\nname DM1\n"+island);
    const std::string extra="id 71\nname Fold_71\n"+island;
    write("a.map",extra,true);
    const ArenaCatalog catalog(dir);
    CHECK(catalog.error.empty() && catalog.entries.size()==3);
    CHECK(catalog.entries.back().id==ArenaId(71));
    CHECK(catalog.Find("71")==catalog.Find("fOlD_71") && catalog.Find(ArenaId(71)));
    CHECK(!catalog.Find("71x") && !catalog.Find("4294967367") && !catalog.Find(ArenaId(2)));
    CHECK(!catalog.Find("-1") && !catalog.Find("") && !catalog.Find("12"));
    write("a.map",extra);
    const ArenaCatalog lf(dir);
    CHECK(lf.error.empty() && lf.Find("71")->checksum==catalog.Find("71")->checksum);

    auto rejected=[&](std::string_view why) {
        const ArenaCatalog invalid(dir);
        CHECK(invalid.entries.empty() && invalid.error.find(why)!=std::string::npos);
    };
    std::ofstream(dir/"a.map",std::ios::binary|std::ios::app)<<" ";
    rejected("checksum");
    std::ofstream(dir/"a.map",std::ios::binary)<<"T3MAP 2\nchecksum 00000000\n";
    rejected("header");
    std::ofstream(dir/"a.map",std::ios::binary)<<std::string(65537,'x');
    rejected("64 KiB");
    write("a.map","id 7\nname dm1\n"+island);
    rejected("duplicate map name");
    write("a.map","id 7\nname 7\n"+island);
    rejected("invalid map name");
    write("a.map","id 256\nname Test\n"+island);
    rejected("invalid or duplicate id");
    write("a.map","id 7\nname Test\n"+fields);
    rejected("missing terrain");
    write("a.map",extra);
    write("c.map","id 71\nname Another\n"+island);
    rejected("duplicate map id");
    fs::remove(dir/"c.map");
    for(const char *bad:{"solid 0 0 0 1 0 1","solid 1 2 3 4 5 6 extra","unknown 1",
                        "bounds 10 10","spawn 0 0 0 0 0","landing 0 0","name Test",
                        "bot 1 0 1 99 0 0","bot 2 1 2 0 1 0","bot 0 0 0 1 1",
                        "pickup 1 nan 0 0 health","pickup 1 0 0 0 invalid",
                        "pickup 99 0 0 0 weapon","pickup 1 12 0 0 armor",
                        "tree 1 1 50 1 Q","fence 2 2 50","shrub 300 0 0",
                        "solid -1 0 -1 1 1 1","solid -199 -4 -199 199 0 199"}) {
        write("a.map",extra+bad+"\n");
        rejected("a.map:");
    }
    std::string oversized=extra;
    for(int i=0;i<5;++i) oversized+="bot 1 0 1 0 0 0\n";
    write("a.map",oversized);
    rejected("invalid bot");
    oversized=extra;
    for(int i=0;i<65;++i) oversized+="pickup 1 0 0 0 armor\n";
    write("a.map",oversized);
    rejected("invalid pickup");
    CHECK(catalog.Find("71")->arena.solids.size()==1); // no live edits
    fs::remove(dir/"a.map");
    fs::remove(dir/"b.map");
    fs::remove(dir/"z.map");
    CHECK(fs::remove(dir));
}

void MigratedData()
{
    Simulation s;
    s.InitWorld(ArenaId::Baseplate);
    CHECK(s.arena.error.empty() && s.arena.solids.empty() && s.arena.garden.empty());
    CHECK(std::abs(s.pitch+std::asin(1.46f/10))<.00001f);
    CHECK(s.bots.size()==4 && s.pickups.size()==5);
    constexpr float facingZ[]={0,4.5f,-3,-.5f};
    for(size_t i=0;i<s.bots.size();++i) {
        const auto &b=s.bots[i];
        CHECK(std::abs(b.yaw-std::atan2(-b.pos.x,b.pos.z-facingZ[i]))<.00001f);
    }
    CHECK(Len(s.arena.landings.front()-V3{0,0,-7})<Epsilon);
    CHECK(Len(s.arena.landings.back()-V3{6,0,6})<Epsilon);
    s.InitWorld(ArenaId::DM1);
    CHECK(s.arena.solids.size()==25 && s.arena.garden.size()==28);
    CHECK(s.arena.garden.front().kind==Decoration::Tree && s.arena.garden[12].kind==Decoration::Fence);
    CHECK(s.arena.garden.back().kind==Decoration::Shrub);
    CHECK(s.bots.size()==4 && s.pickups.size()==24);
    constexpr V3 targets[]={{-25.6f,32.48f,-6},{24.32f,34.8f,-7},{17.92f,13.92f,8},{-12.8f,4.64f,10}};
    for(size_t i=0;i<s.bots.size();++i) {
        const auto &b=s.bots[i];
        CHECK(Len(b.pos-targets[i])<Epsilon);
        const V3 face=s.player-b.pos;
        CHECK(std::abs(b.yaw-std::atan2(face.x,-face.z))<.00001f);
    }
    for(const V3 p:s.arena.landings) CheckPlacement(s.arena,p,s.BodyRadius,Height);
    CHECK(Len(s.arena.landings.front()-V3{-3.8f,23.2f,-2.2f})<Epsilon);
    CHECK(Len(s.arena.landings.back()-V3{-3,37.12f,-15})<Epsilon);
    CHECK(!s.arena.Load(ArenaId(300),s.bots,s.pickups));
    CHECK(!s.arena.error.empty() && s.arena.id==ArenaId::DM1);
    CHECK(s.arena.solids.size()==25 && s.bots.size()==4 && s.pickups.size()==24);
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
    FileCatalog();
    MigratedData();
    LayoutAndRespawn();
    for(int hz:{30,120}) BridgeMovement(hz);
    ValleyWall();
    SideReflection();
    std::puts("DM1 arena checks passed");
}
