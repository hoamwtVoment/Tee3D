#include "Simulation.h"
#include "Protocol.h"
#include "../server/Room.h"
#include "../client/DomainCuts.h"
#include <cstdio>
#include <cstdlib>

namespace {
using namespace tee;

#define CHECK(condition) do { if(!(condition)) { \
    std::fprintf(stderr,"ShrineTests line %d: %s\n",__LINE__,#condition); std::exit(1); \
} } while(false)

void Start(Simulation &s)
{
    CHECK(s.GrantShrine() && !s.GrantShrine());
    const auto ammo=s.ammo;
    const auto slot=s.weapon;
    s.inputFrame.keysPressed['R']=true;
    s.Step(.02f);
    s.inputFrame={};
    CHECK(!s.hasShrine && s.shrine.Active() && !s.GrantShrine());
    CHECK(s.ammo==ammo && s.weapon==slot);
}

void RangeAndTime()
{
    for(int fps:{30,50,120}) {
        Simulation s;
        s.InitWorld();
        s.GrantAll();
        s.Select(Gun);
        CHECK(!s.hasShrine && !s.shrine.Active());
        s.bots[0].pos={Shrine::Radius,0,0};
        s.bots[1].pos={-Shrine::Radius-.1f,0,0};
        s.bots[2].armor=10;
        s.bots[3].spectator=true;
        s.bots[3].alive=false;
        Start(s);
        float dt=1.f/fps;
        for(int i=1;i<8*fps/5;++i) s.Step(dt);
        CHECK(s.bots[0].health==10 && s.pickups[0].visible);
        s.shots.push_back({{0,5,0},{},0,.001f,0,Grenade,true});
        s.Step(dt);
        CHECK(s.shots.empty() && s.health==10 && !s.pickups[0].visible);
        CHECK(s.bots[0].health==8 && s.bots[1].health==10);
        CHECK(s.bots[2].health==9 && s.bots[2].armor==7);
        s.player={-12,0,0};
        s.bots[0].pos.x+=1;
        s.bots[1].pos.x+=1;
        for(int i=0;i<fps/5;++i) s.Step(dt);
        CHECK(s.bots[0].health==8 && s.bots[1].health==8);
        CHECK(LenSq(s.shrine.origin)==0 && s.bots[3].health==10);
        for(int i=0;i<12*fps;++i) s.Step(dt);
        CHECK(s.shrine.Active());
        for(int i=0;i<(Shrine::Duration-12)*fps;++i) s.Step(dt);
        CHECK(s.kills>=4 && s.health==10 && !s.shrine.Active());
        const float health=s.bots[1].alive ? s.bots[1].health : 10;
        const int kills=s.kills;
        for(int i=0;i<4*fps;++i) s.Step(dt);
        CHECK(s.arena.shards.empty());
        CHECK(s.pickups[0].visible && s.bots[1].health==health && s.kills==kills);
        CHECK(s.GrantShrine());
        s.SpawnPlayer();
        CHECK(!s.hasShrine && !s.shrine.Active());
    }
}

void Building()
{
    for(float yaw:{0.f,.83f,-1.76f}) {
        Simulation s;
        s.InitWorld();
        s.bots.clear();
        s.yaw=yaw;
        Start(s);
        CHECK(s.arena.shrines.empty());
        for(int i=0;i<300;++i) s.Step(.02f);
        CHECK(s.arena.shrines.size()==1);
        const auto pose=s.shrine.Pose();
        auto point=[&](V3 p) { return pose.base+pose.World(p); };
        V3 n{};
        float dist=20;
        CHECK(s.arena.Cast(point({5.16f,4,8}),-pose.z,dist,n));
        CHECK(std::abs(dist-4.64f)<.001f && Dot(n,pose.z)>.999f);
        dist=2;
        CHECK(!s.arena.Cast(point({0,4,3.8f}),-pose.z,dist,n)); // open mouth
        V3 feet=point({0,11,0}),v{0,-5,0};
        s.arena.Constrain(feet,v);
        CHECK(s.arena.Grounded(feet) && v.y==0 && std::abs(feet.y-11.05f)<.001f);
        feet=point({5.16f,4,4.1f});
        v=pose.x-pose.z*9;
        s.arena.Constrain(feet,v);
        CHECK(std::abs(Dot(feet-pose.base,pose.z)-4.22f)<.001f && Len(v-pose.x)<.001f);
        // A hook latches onto the building and must not stay in midair on cancel.
        s.player=point({0,0,10});
        s.yaw=std::remainder(yaw+PI,2*PI);
        s.pitch=0;
        s.firstPerson=true;
        s.inputFrame.mouseDown[1]=true;
        for(int i=0;i<5;++i) s.Step(.02f);
        CHECK(s.hook.Attached() && s.hook.anchor==HookLine::ShrineAnchor);
        s.inputFrame.keysPressed['R']=true;
        s.Step(.02f);
        CHECK(!s.hook.Attached() && !s.shrine.Active() && s.arena.shrines.empty());
        CHECK(!s.hasShrine);
        s.inputFrame={};
        for(int i=0;i<30;++i) s.Step(.02f);
        CHECK(s.pickups[0].visible);
    }
}

void Emergence()
{
    Simulation s;
    s.InitWorld(ArenaId::DM1);
    Start(s);
    CHECK(s.shrine.groundY<s.shrine.platformY);
    const float ground=s.shrine.groundY;
    float top=ground;
    for(int i=0;i<220;++i) {
        s.Step(.02f);
        const auto p=s.shrine.Pose();
        for(const auto &body:s.arena.shrines) {
            for(const auto &part:body.Parts()) CHECK(part.low.y+p.base.y>=ground-.001f);
        }
        const float next=s.arena.SurfaceBelow({p.base.x,50,p.base.z});
        CHECK(next>=top-.001f && next<top+1);
        top=next;
    }
    CHECK(top>s.shrine.platformY+10);
    s.SpawnPlayer();
    CHECK(s.arena.shrines.empty());
}

void WallPlacement()
{
    // The east bank at X=16 is higher than the caster. A point sample
    // limited to the player's Y put the entire stair and jaw inside it.
    constexpr V3 wall{14.1f,0,-2.1f};
    for(float yaw:{-PI*.5f,-1.39f,-1.73f,.22f,2.73f}) {
        Simulation s;
        s.InitWorld(ArenaId::DM1);
        s.player=wall;
        s.yaw=yaw;
        Start(s);
        const auto &cast=s.shrine;
        CHECK(LenSq(cast.origin-wall)<.00001f && s.yaw==yaw);
        CHECK(cast.platformY>=cast.groundY);
        if(yaw<0) CHECK(cast.platformY>=4.64f && cast.platformY<15.f);
        s.shrine.age=6;
        const auto pose=cast.Pose();
        CHECK(s.arena.SurfaceBelow(pose.base)==cast.groundY);
        s.SyncShrineBodies();
        // There must also be a solid pier directly beneath the stairs,
        // even if a shelf only supports one corner of the building.
        CHECK(s.arena.OnShrine(pose.base+V3{0,(cast.groundY-pose.base.y)*.5f+.1f,0}));
        CHECK(std::abs(pose.base.x)<s.arena.halfWidth && std::abs(pose.base.z)<s.arena.halfDepth);
        // Verify the whole oriented volume by an independent grid of
        // vertical probes, including the eave overhang beyond the columns.
        for(int x=-39;x<=39;++x) for(int z=-25;z<=25;++z) {
            const V3 p=pose.base+pose.World({x*.25f,0,z*.25f});
            for(const auto &box:s.arena.solids) {
                if(p.x<=box.low.x || p.x>=box.high.x || p.z<=box.low.z || p.z>=box.high.z) continue;
                CHECK(box.high.y<=p.y+.001f || box.low.y>=p.y+12.3f);
            }
        }
        // The selected heading and elevation travel in the existing wire
        // fields. A peer must not solve the site again from a different view.
        wire::Writer bytes;
        wire::ShrineState(bytes,s);
        wire::Reader reader{bytes.data};
        Simulation view;
        view.InitWorld(ArenaId::DM1);
        wire::ShrineState(reader,view);
        CHECK(reader.data.empty() && view.arena.shrines.size()==1);
        const auto &body=view.arena.shrines.front();
        CHECK(LenSq(body.pose.base-pose.base)<.00001f && LenSq(body.pose.z-pose.z)<.00001f);
        CHECK(view.arena.OnShrine(pose.base+pose.World({5.16f,4,2.8f})));
    }

    // A shelf across the outer eave doesn't contain the centre. The lower
    // obstruction raises the roof into it; reversing storage order must
    // give the same answer. Leave the higher, clear ceiling alone.
    Simulation s;
    s.InitWorld();
    s.arena.solids={{{-36,12.8f,17},{36,14,19}},{{-36,0,10},{36,2,15}},
                    {{-36,30,-36},{36,32,36}}};
    Start(s);
    const auto a=s.shrine;
    CHECK(a.platformY<30);
    s.SpawnPlayer();
    std::reverse(s.arena.solids.begin(),s.arena.solids.end());
    Start(s);
    CHECK(s.shrine.platformY==a.platformY && s.shrine.yaw==a.yaw);
    CHECK(a.platformY>=14 || std::abs(a.yaw)>.1f);
}

void Fractures()
{
    for(ArenaId id:{ArenaId::Baseplate,ArenaId::DM1}) {
        Simulation s;
        s.InitWorld(id);
        s.bots.clear();
        Start(s);
        auto tick=[&](int steps) { while(steps-->0) s.Step(.02f); };
        tick(108);
        CHECK(s.arena.shards.empty());
        tick(5);
        CHECK(s.arena.shards.size()==1);
        const auto piece=s.arena.shards.front();
        CHECK(Len(piece.home-s.shrine.origin)>9);
        const V3 up{0,1,0};
        CHECK(piece.Edge(piece.home)<-Simulation::BodyRadius);
        for(int i=0;i<piece.edges;++i) CHECK(std::abs(piece.Edge(piece.home+piece.rim[i]))<.001f);
        s.player=piece.home+up*piece.Offset();
        s.velocity={};
        tick(48);
        CHECK(s.arena.shards.size()==1);
        const float top=piece.home.y+s.arena.shards.front().Offset();
        CHECK(s.grounded && std::abs(s.player.y-top)<.001f);
        CHECK(!s.arena.Grounded(piece.home));
        CHECK(s.arena.SurfaceBelow(piece.home)<piece.home.y-.5f);
        CHECK(s.arena.SurfaceBelow(s.player+up)==top);
        V3 feet=piece.home-up*.05f,vel=-up,n{};
        s.arena.Constrain(feet,vel);
        CHECK(feet.y<piece.home.y && !s.arena.Grounded(feet));
        float dist=5;
        CHECK(s.arena.Cast(s.player+up*2,-up,dist,n));
        CHECK(std::abs(dist-2.f)<.001f && n.y>.99f);
        dist=1.2f;
        CHECK(!s.arena.Cast(piece.home+up,-up,dist,n));
        dist=4;
        CHECK(s.arena.Cast(piece.home-up*.5f,piece.normal[0],dist,n));
        CHECK(dist>1 && dist<2.5f && Dot(n,piece.normal[0])<-.99f);
        tick(12);
        CHECK(s.arena.shards.size()==2);
        Simulation grapple=s;
        grapple.player=piece.home+up*(s.arena.shards.front().Offset()+4);
        grapple.firstPerson=true;
        grapple.pitch=-PI*.5f;
        grapple.inputFrame.mouseDown[1]=true;
        for(int i=0;i<4;++i) grapple.Step(.02f);
        CHECK(grapple.hook.Attached());
        CHECK(std::abs(grapple.hook.point.y-piece.home.y-grapple.arena.shards.front().Offset())<.001f);
        grapple.inputFrame.keysPressed['R']=true;
        grapple.Step(.02f);
        grapple.inputFrame.keysPressed['R']=false;
        for(int i=0;i<6;++i) grapple.Step(.02f);
        CHECK(grapple.hook.Attached());
        CHECK(std::abs(grapple.hook.point.y-piece.home.y-grapple.arena.shards.front().Offset())<.001f);
        wire::Writer packet;
        wire::ShrineState(packet,s);
        wire::Reader in{packet.data};
        Simulation view;
        view.InitWorld(id);
        wire::ShrineState(in,view);
        CHECK(in.data.empty() && view.arena.shards.size()==2);
        CHECK(view.arena.Grounded(s.player) && !view.arena.Grounded(piece.home));
        CHECK(Len(view.arena.shards[0].rim[1]-piece.rim[1])<.001f);
        // Jump from the floating surface and land on it again. Separately,
        // let an unassisted Tee fall through the exact old footprint.
        Simulation jump=s;
        jump.inputFrame.keysPressed[VK_SPACE]=true;
        jump.Step(.02f);
        jump.inputFrame={};
        CHECK(!jump.grounded && jump.velocity.y>0 && jump.player.y>top && jump.doubleJump);
        for(int i=0;i<125 && !jump.grounded;++i) jump.Step(.02f);
        CHECK(jump.grounded && std::abs(jump.player.y-piece.home.y-jump.arena.shards.front().Offset())<.001f);
        Simulation drop=s;
        drop.player=piece.home+up*.25f;
        drop.grounded=false;
        for(int i=0;i<120 && !drop.grounded;++i) drop.Step(.02f);
        CHECK(drop.grounded && drop.player.y<piece.home.y-1);
        const float landing=drop.player.y;
        drop.inputFrame.keysPressed['R']=true;
        drop.Step(.02f);
        drop.inputFrame={};
        for(int i=0;i<55;++i) drop.Step(.02f);
        CHECK(drop.grounded && drop.arena.shards.empty());
        CHECK(std::abs(drop.player.y-(id==ArenaId::DM1 ? landing : piece.home.y))<.001f);
        s.inputFrame.keysPressed['R']=true;
        tick(1);
        s.inputFrame={};
        CHECK(!s.shrine.Active() && s.arena.shrines.empty());
        tick(20);
        CHECK(s.grounded && s.player.y<top && s.player.y>piece.home.y+.1f);
        tick(28);
        CHECK(s.arena.shards.empty() && s.grounded);
        CHECK(Len(s.player-piece.home)<.001f && s.arena.Grounded(piece.home));
    }
}

void UnevenIslands()
{
    // Exercise every new outline, not just the first cut on a particular
    // map. The centre must fit a Tee and all vertices must lie on the hull.
    unsigned kinds=0;
    int uneven=0;
    float shortest=10,longest=0;
    for(int i=0xd000;i<=0xffff;++i) {
        MapShard s;
        s.seed=uint16_t(i);
        s.Shape();
        CHECK(s.edges>=5 && s.edges<=MapShard::MaxEdges);
        kinds|=1u<<s.edges;
        CHECK(s.Edge(s.home)<-Simulation::BodyRadius);
        float extent=0,shortEdge=10,longEdge=0;
        for(int k=0;k<s.edges;++k) {
            CHECK(std::abs(s.Edge(s.rim[k]))<.0001f);
            extent=std::max(extent,Len(s.rim[k]));
            const float side=Len(s.rim[k]-s.rim[(k+1)%s.edges]);
            shortEdge=std::min(shortEdge,side);
            longEdge=std::max(longEdge,side);
        }
        if(longEdge>1.9f*shortEdge) ++uneven;
        CHECK(extent<MapShard::Bound);
        shortest=std::min(extent,shortest);
        longest=std::max(extent,longest);
    }
    CHECK(kinds==0x1e0 && longest-shortest>1 && uneven>10000);
    Simulation s;
    s.InitWorld(ArenaId::DM1);
    s.bots.clear();
    Start(s);
    for(int i=0;i<221;++i) s.Step(.02f);
    CHECK(s.arena.shards.size()==2);
    const auto &a=s.arena.shards;
    s.player=a[0].home+V3{0,a[0].Offset(),0};
    float low=s.player.y,high=low;
    int opposite=0;
    for(int i=0;i<300;++i) {
        s.Step(.02f);
        CHECK(s.grounded && std::abs(s.player.y-a[0].home.y-a[0].Offset())<.001f);
        CHECK(!s.arena.Grounded(a[0].home));
        low=std::min(low,s.player.y);
        high=std::max(high,s.player.y);
        if((a[0].Offset()-a[0].previous)*(a[1].Offset()-a[1].previous)<0) ++opposite;
    }
    CHECK(high-low>.45f && opposite>10);
    CHECK(a.size()>=3 && a[0].seed!=a[1].seed);
}

void WorldCuts()
{
    using namespace cuts;
    for(ArenaId id:{ArenaId::DM1,ArenaId::Baseplate}) {
        Simulation s;
        s.InitWorld(id);
        Start(s);
        std::vector<Stroke> first,other;
        auto save=[&](Stroke line){ first.push_back(line); };
        Field(s.arena,s.shrine,save);
        CHECK(first.empty());
        s.shrine.age=3.375f;
        Field(s.arena,s.shrine,save);
        s.yaw+=PI;
        s.player+=V3{5,0,-3};
        s.SetViewMode(3);
        s.SyncCamera();
        Field(s.arena,s.shrine,[&](Stroke line){ other.push_back(line); });
        CHECK(first.size()>80 && first.size()==other.size());
        int quadrants=0,ground=0,walls=0,air=0;
        float farthest=0;
        for(size_t i=0;i<first.size();++i) {
            const auto &line=first[i];
            CHECK(LenSq(line.start-other[i].start)==0 && LenSq(line.end-other[i].end)==0);
            CHECK(LenSq(line.side-other[i].side)==0 && LenSq(line.side)>.0001f);
            CHECK(s.shrine.Contains(line.start) && s.shrine.Contains(line.end));
            CHECK(line.opacity>=0 && line.opacity<=1);
            if(line.layer==Layer::Air) ++air;
            if(line.layer==Layer::Wall) {
                ++walls;
                CHECK(line.start.x==line.end.x || line.start.z==line.end.z);
            }
            if(line.layer==Layer::Ground) {
                ++ground;
                CHECK(line.start.y==line.end.y);
                auto p=(line.start+line.end)*.5f;
                quadrants|=1<<((p.x>0 ? 2 : 0)+(p.z>0 ? 1 : 0));
                farthest=std::max(farthest,Len(p-s.shrine.origin));
            }
        }
        CHECK(quadrants==15 && ground>20 && air>20);
        CHECK(id==ArenaId::DM1 ? walls>40 && farthest>32 : walls==0 && farthest>120);
        first.clear();
        other.clear();
        const V3 delta{4,1,-3};
        Cleave(s.shrine.origin,1,s.shrine,save);
        Cleave(s.shrine.origin+delta,1,s.shrine,[&](Stroke line){ other.push_back(line); });
        CHECK(first.size()==other.size());
        int blades=0;
        for(size_t i=0;i<first.size();++i) {
            const auto &line=first[i];
            CHECK(Len(line.start+delta-other[i].start)<.0001f && Len(line.end+delta-other[i].end)<.0001f);
            if(line.layer==Layer::Cleave) ++blades;
        }
        CHECK(blades>=16);
        std::printf("Cuts %s: %d ground, %d walls, %d air, %d target ribbons\n",
                    ArenaName(id),ground,walls,air,blades);
        first.clear();
        Cleave(s.shrine.origin+V3{Shrine::Radius+1,0,0},1,s.shrine,save);
        s.shrine={};
        Field(s.arena,s.shrine,save);
        Cleave(s.player,1,s.shrine,save);
        CHECK(first.empty());
    }
}

void SharedRide()
{
    Room room;
    room.Join(1);
    auto &a=room.seats[1].game;
    CHECK(a.GrantShrine());
    a.inputFrame.keysPressed['R']=true;
    for(int i=0;i<115;++i) room.Tick();
    CHECK(a.arena.shards.size()==1);
    const auto piece=a.arena.shards.front();
    a.player=piece.home+V3{0,piece.Offset(),0};
    a.velocity={};
    room.Join(2);
    room.Observe(2,true);
    // A late observer receives the actual heights, not an independent
    // animation clock. Round-trip each tick through lift, hover and return.
    Simulation view;
    view.InitWorld(room.map);
    auto receive=[&] {
        auto snapshot=room.Snapshot(2);
        wire::Writer bytes;
        wire::ShrineState(bytes,snapshot);
        wire::Reader reader{bytes.data};
        wire::ShrineState(reader,view);
        CHECK(reader.data.empty() && view.arena.shards.size()==a.arena.shards.size());
        for(size_t i=0;i<view.arena.shards.size();++i) {
            const auto &wirePiece=view.arena.shards[i],&local=a.arena.shards[i];
            CHECK(wirePiece.Offset()==local.Offset() && wirePiece.edges==local.edges);
            CHECK(LenSq(wirePiece.home-local.home)==0);
            for(int j=0;j<local.edges;++j) CHECK(LenSq(wirePiece.rim[j]-local.rim[j])<.000001f);
        }
        CHECK(a.grounded && view.arena.Grounded(a.player));
    };
    int up=0,down=0;
    for(int i=0;i<345;++i) {
        const float before=a.player.y;
        room.Tick();
        receive();
        CHECK(!view.arena.shards.empty() && !view.arena.Grounded(piece.home));
        CHECK(std::abs(view.arena.shards.front().Offset()+piece.home.y-a.player.y)<.001f);
        if(i>=45) {
            up+=a.player.y>before;
            down+=a.player.y<before;
        }
    }
    CHECK(up>10 && down>10 && view.arena.shards.size()>=2);
    a.inputFrame.keysPressed['R']=true;
    room.Tick();
    receive();
    CHECK(view.arena.shrines.empty() && !view.arena.shards.empty());
    for(int i=0;i<50;++i) {
        room.Tick();
        receive();
    }
    CHECK(view.arena.shards.empty() && view.arena.Grounded(piece.home) && Len(a.player-piece.home)<.001f);
}

void RoomLifecycle()
{
    Room room;
    room.Join(1);
    room.Join(2);
    Simulation &a=room.seats[2].game;
    Simulation &b=room.seats[1].game;
    CHECK(a.GrantShrine());
    a.inputFrame.keysPressed['R']=true;
    for(int i=0;i<81;++i) room.Tick();
    b.inputFrame.keysPressed['2']=true;
    b.inputFrame.mousePressed[0]=true;
    room.Tick();
    CHECK(b.shots.empty() && b.health==8 && a.health==10);
    CHECK(b.arena.shrines.size()==1 && room.Snapshot(1).arena.shrines.size()==1);
    // Lower seat ID is simulated first. It must not see the old collider
    // or lose an in-flight shot on the very tick the higher ID cancels.
    b.shots.push_back({{0,7,0},{},0,2.f,0,Grenade,true});
    a.inputFrame.keysPressed['R']=true;
    room.Tick();
    CHECK(!a.shrine.Active() && b.shots.size()==1 && b.health==8);
    CHECK(b.arena.shrines.empty() && room.Snapshot(1).otherShrines.empty());
    CHECK(a.GrantShrine());
    a.inputFrame.keysPressed['R']=true;
    room.Tick();
    CHECK(a.shrine.Active());
    room.Observe(2,true);
    CHECK(!a.GrantShrine() && !a.shrine.Active());
    CHECK(room.Snapshot(1).otherShrines.empty() && room.Snapshot(1).arena.shrines.empty());
    room.Observe(2,false);
    CHECK(a.GrantShrine());
    room.Respawn(2);
    CHECK(!a.hasShrine);
    a.respawn=1;
    CHECK(!a.GrantShrine());
}
}

int main()
{
    RangeAndTime();
    Building();
    Emergence();
    WallPlacement();
    Fractures();
    UnevenIslands();
    WorldCuts();
    SharedRide();
    RoomLifecycle();
    std::puts("Shrine checks passed");
}
