#include "Simulation.h"
#include "Tuning.h"
#include "Motion.h"

#include <cstdio>
#include <cstdlib>

namespace {
using namespace ninslash;

// Unlike assert(), these checks also run in a Release build.
#define CHECK(condition) do { if(!(condition)) { \
    std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition); std::exit(1); \
} } while(false)

constexpr float Tick = 1.f / 120;

void Tap(Simulation& s, int key)
{
    s.inputFrame.keysPressed[key] = true;
    s.Step(Tick);
    s.inputFrame.keysPressed[key] = false;
}

void SoloMatches()
{
    for(int seed:{1,314159,764159,123456,987654,550000}) {
        Simulation s;
        s.InitWorld(ArenaId(seed));
        s.aiLevel=2;
        int attacks=0,jumps=0;
        for(int i=0;i<600;i++) {
            s.Step(.02f);
            for(auto &b:s.bots) {
                if(b.velocity.y>5) jumps++;
                CHECK(std::isfinite(b.pos.x+b.pos.y+b.pos.z));
            }
            for(auto &event:s.sounds) if(event.cue==Cue::Pop) attacks++;
        }
        CHECK(attacks>0 && jumps>0);
    }
}

void DevicesAndAI()
{
    Simulation s;
    auto start=[&](Device kind,float phase=0) {
        s.InitWorld();
        s.bots.clear();
        s.pickups.clear();
        s.arena.devices={{kind,{},3,phase,1}};
    };
    start(Device::Acid);
    s.Step(.02f);
    CHECK(s.health==8);
    for(int i=0;i<20;i++) s.Step(.02f);
    CHECK(s.health==6);
    s.inputFrame.keysPressed[VK_SPACE]=true;
    for(int i=0;i<20;i++) s.Step(.02f);
    CHECK(s.health==6);
    start(Device::Laser,3.5f);
    s.Step(.02f);
    CHECK(s.health==10 && s.arena.devices[0].Warning(s.time));
    for(int i=0;i<26;i++) s.Step(.02f);
    CHECK(s.respawn>0);
    start(Device::Flame);
    s.Step(.02f);
    CHECK(s.health==7);
    start(Device::Saw);
    s.spectator=true;
    s.bots.emplace_back();
    s.Step(.02f);
    CHECK(!s.bots[0].alive && s.health==10 && s.kills==0 && !s.hitConfirm);
    start(Device::Belt);
    Simulation predicted=s;
    for(int i=0;i<10;i++) {
        s.Step(.02f);
        predicted.PredictMovement(.02f);
    }
    CHECK(std::abs(s.player.z-2)<.01f && Len(predicted.player-s.player)<.01f);
    s.inputFrame.keysPressed[VK_SPACE]=true;
    s.Step(.02f);
    CHECK(std::abs(s.player.z-2)<.01f);

    s.InitWorld();
    s.aiLevel=2;
    s.bots.resize(1);
    s.bots[0].pos={0,0,-18};
    for(int i=0;i<300;i++) s.Step(.02f);
    CHECK(s.bots[0].pos.z>-16 && s.health<10);
    s.InitWorld();
    s.aiLevel=3;
    s.bots.resize(1);
    s.arena.id=ArenaId::DM1;
    s.arena.solids={{{-30,-1,-30},{30,0,30}},{{-30,0,-6},{30,20,-5}}};
    for(int i=0;i<250;i++) s.Step(.02f);
    CHECK(s.health==10 && s.shots.empty());
}

void HookHints()
{
    Simulation s;
    s.InitWorld();
    using Hint=Simulation::HookHint;
    CHECK(s.HookTarget()==Hint::Character);
    s.inputFrame.mouseDown[1]=true;
    for(int i=0;i<10;i++) s.Step(.01f);
    CHECK(s.hook.Attached() && s.hook.anchor==0);
    s.InitWorld();
    s.rules.playerHooking=0;
    s.aimPoint={0,1, -10};
    CHECK(s.HookTarget()!=Hint::Character);
    s.aimPoint={0,0,-20};
    CHECK(s.HookTarget()==Hint::Far);
    s.aimPoint={0,0,-8};
    CHECK(s.HookTarget()==Hint::Terrain);
    const float edge=std::sqrt(std::pow(s.rules.hookLength*tuning::UnitsPerPixel,2.f)-
                               s.BodyOffset.y*s.BodyOffset.y);
    s.aimPoint={0,0,-edge+.01f};
    CHECK(s.HookTarget()==Hint::Terrain);
    s.aimPoint={0,0,-edge-.01f};
    CHECK(s.HookTarget()==Hint::Far);
    s.aimPoint={0,20,0};
    CHECK(s.HookTarget()==Hint::None);
    s.arena.id=ArenaId::DM1;
    s.arena.solids={{{-4,0,-5},{4,5,-4}}};
    s.rules.playerHooking=1;
    s.aimPoint={0,1,-10};
    CHECK(s.HookTarget()==Hint::Terrain);
    s.inputFrame.mouseDown[1]=true;
    for(int i=0;i<6;i++) s.Step(.01f);
    CHECK(s.hook.Attached() && s.hook.anchor<0);
}

void CameraAndControls()
{
    Simulation s;
    s.InitWorld();
    CHECK(!s.firstPerson && s.weapon == Hammer);
    CHECK(s.bots.size() == 4 && s.pickups.size() >= 5);
    const V3 target = s.bots.front().pos + s.BodyOffset;
    const V3 local = s.player + s.BodyOffset - s.camEye;
    const V3 up = Cross(s.Right(), s.aimDir);
    const float y = .5f - Dot(local, up) / (Dot(local, s.aimDir) * 2 * std::tan(28 * PI / 180));
    CHECK(.68f < y && y < .72f);
    CHECK(Len(s.aimPoint - target) < .001f);
    for(int i = 0; i < 16; ++i)
    {
        Tap(s, VK_F5);
        CHECK(s.firstPerson == (i % 2 == 0));
        CHECK(Len(s.aimPoint - target) < .001f);
    }
    Tap(s, VK_ADD);
    CHECK(Len(s.aimPoint - target) < .001f);
    for(int key : {'A', 'D'})
    {
        s.InitWorld();
        s.inputFrame.keysDown[key] = true;
        for(int i = 0; i < 30; ++i)
            s.Step(Tick);
        CHECK(s.yaw == 0 && s.player.z == 0 && s.stride > 0);
        CHECK(key == 'D' ? s.player.x > 0 : s.player.x < 0);
        const M4 view = LookAt(s.camEye, s.camTarget, {0, 1, 0});
        CHECK(view.m[0][0] > .999f);
    }
    s.inputFrame.mouseDx = 37;
    s.Step(Tick);
    CHECK(s.yaw > 0 && s.aimDir.x > 0 && s.WorldAim().x > 0);
    s.inputFrame = {};
    Tap(s, VK_SPACE);
    Tap(s, VK_SPACE);
    CHECK(!s.grounded && !s.doubleJump);
    for(int i = 0; i < 160; ++i)
        s.Step(Tick);
    CHECK(s.grounded && s.doubleJump && s.player.y == 0);
}

void AlternateViews()
{
    Simulation s;
    s.InitWorld();
    const auto mark=s.aimPoint;
    const auto center=s.player+s.BodyOffset;
    Tap(s,VK_F6);
    CHECK(s.ViewMode()==2 && Dot(s.camEye-center,s.Right())>1);
    CHECK(Len(s.aimPoint-mark)<.001f && Dot(s.aimDir,Normalize(mark-s.camEye))>.999f);
    CHECK(Dot(s.CameraUp(),V3{0,1,0})>.9f && s.bodyOpacity>.9f);
    Tap(s,VK_F7);
    CHECK(s.ViewMode()==3 && Dot(s.camEye-center,s.Forward())>4);
    CHECK(Len(s.camTarget-center)<.001f && Dot(s.CameraUp(),V3{0,1,0})>.9f);
    CHECK(Len(s.aimPoint-mark)<.001f && Dot(s.WorldAim(),s.aimDir)<-.9f);
    Tap(s,VK_F7);
    CHECK(s.ViewMode()==0);
    Tap(s,VK_F5);
    Tap(s,VK_F6);
    CHECK(s.ViewMode()==2 && Len(s.aimPoint-mark)<.001f);
    Tap(s,VK_F6);
    Tap(s,VK_F7);
    Tap(s,VK_F5);
    CHECK(s.ViewMode()==1 && !s.frontView && !s.shoulderView);

    for(int view:{2,3}) {
        s.InitWorld();
        s.SetViewMode(view);
        for(int i=-160;i<=160;++i) {
            s.pitch=i*.01f;
            s.SyncCamera();
            CHECK(s.camEye.y>.229f && Len(s.CameraUp())>.999f);
            CHECK(std::abs(Dot(s.CameraUp(),s.aimDir))<.001f);
            CHECK(Dot(s.aimDir,Normalize(s.camTarget-s.camEye))>.999f);
        }
        s.arena.id=ArenaId::DM1;
        s.arena.solids={{{1,-1,-10},{2,10,10}},{{-6,-1,-3},{6,10,-2}}};
        s.pitch=0;
        s.SyncCamera();
        CHECK(s.camEye.x<.83f && s.camEye.z>-1.83f);
    }
}

void VerticalContacts()
{
    for(int mode:{0,1,2,3}) {
        for(int w=Hammer;w<WeaponCount;++w) {
            Simulation s;
            s.InitWorld();
            s.GrantAll();
            s.Select(w);
            s.SetViewMode(mode);
            s.bots.resize(1);
            s.bots[0].pos={0,2*s.BodyRadius,0};
            s.pitch=PI/2;
            s.SyncCamera();
            CHECK(s.WorldAim().y>.999f);
            if(mode!=3) {
                CHECK(s.aimDir.y>.999f);
                CHECK(Len(s.camEye-s.bots[0].pos-s.BodyOffset)>s.BodyRadius);
            }
            s.Fire();
            for(int i=0;i<18;++i) s.Step(Tick);
            CHECK(s.bots.front().health<10);
        }
    }
    const auto pose=motion::SampleHammer(motion::StrikeTime,1,false);
    CHECK(Normalize(pose.Head()).y>.98f);
    // An intervening platform still blocks an upward swing.
    Simulation s;
    s.InitWorld();
    s.arena.id=ArenaId::DM1;
    s.arena.solids={{{-4,2,-4},{4,2.4f,4}}};
    s.bots.resize(1);
    s.bots[0].pos={0,2.4f,0};
    s.pitch=PI/2;
    s.Fire();
    for(int i=0;i<18;++i) s.Step(Tick);
    CHECK(s.bots[0].health==10);
}

void StaticTargetsAndFeedback()
{
    Simulation s;
    s.InitWorld();
    const auto spawn = s.bots;
    for(int i = 0; i < 300; ++i)
        s.Step(Tick);
    CHECK(s.shots.empty() && s.health == 10);
    s.Select(Gun);
    s.Fire();
    CHECK(s.attackAge == 0 && s.ammo[Gun] == 9);
    for(int i = 0; i < 18; ++i)
        s.Step(Tick);
    CHECK(s.bots[0].health == 9 && s.hitConfirm > 0 && s.bots[0].hitFlash > 0);
    for(int i = 0; i < 48; ++i)
        s.Step(Tick);
    CHECK(s.ammo[Gun] == 10 && s.hitConfirm == 0);
    s.GrantAll();
    s.Select(Rifle);
    s.inputFrame.mouseDown[0] = true;
    for(int i = 0; i < 300 && s.bots[0].alive; ++i)
        s.Step(Tick);
    CHECK(!s.bots[0].alive && s.kills == 1 && s.bots[0].respawn == 3);
    s.inputFrame = {};
    for(int i = 0; i < 359; ++i)
        s.Step(Tick);
    CHECK(!s.bots[0].alive);
    s.Step(Tick);
    CHECK(s.bots[0].alive && s.bots[0].health == 10 && s.bots[0].spawnFlash > 0);
    CHECK(!s.effects.empty() && s.effects.back().kind == EffectKind::Spawn);
    for(size_t i = 0; i < s.bots.size(); ++i)
    {
        CHECK(LenSq(s.bots[i].pos - spawn[i].pos) == 0);
        CHECK(s.bots[i].yaw == spawn[i].yaw && s.bots[i].weapon == spawn[i].weapon);
    }
}

void OrbitAndParallax()
{
    Simulation s;
    s.InitWorld();
    const V3 center = s.bots[0].pos + s.BodyOffset;
    const float rise = Dot(s.camEye - s.BodyOffset, Cross(s.Right(), s.aimDir));
    // Neither a body covering the eye nor a crossing target is allowed to
    // translate or steer the camera, including at steep shoulder angles.
    for(int mode:{0,1,2,3}) {
        s.InitWorld();
        s.SetViewMode(mode);
        s.bots.clear();
        for(float tilt:{-1.3f,-.3f,0.f,.8f,1.3f}) {
            s.pitch=tilt;
            s.SyncCamera();
            const V3 eye=s.camEye,axis=s.aimDir;
            s.bots.resize(1);
            for(float depth:{0.f,2.f,9.f,16.f}) {
                s.bots[0].pos=eye+axis*depth-s.BodyOffset;
                s.SyncCamera();
                CHECK(Len(s.camEye-eye)<.00001f && Len(s.aimDir-axis)<.00001f);
            }
            s.bots.clear();
        }
    }
    s.InitWorld();
    for(float distance : {1.72f, 2.f, 3.f, 5.f, 6.75f})
    {
        s.player = s.bots[0].pos - V3{0, 0, distance};
        V3 last{};
        for(int step = -136; step <= 118; ++step)
        {
            s.pitch = step * .01f;
            s.SyncCamera();
            CHECK(Len(s.camEye - last) < .08f || step == -136);
            CHECK(Dot(s.aimDir, Normalize(s.aimPoint - s.camEye)) > .9999f);
            last = s.camEye;
        }
    }
    // A short-range third-person shot must converge from the hand, not
    // travel parallel to the elevated camera ray.
    for(float distance : {1.72f, 2.2f, 4.f, 9.f, 25.f})
    {
        s.InitWorld();
        s.player = s.bots[0].pos + V3{0, 0, distance};
        s.pitch = -std::asin(rise / distance);
        s.SyncCamera();
        Tap(s, VK_F5);
        const V3 prop = s.Muzzle() - s.camEye;
        CHECK(Dot(prop, s.Right()) > .1f && Dot(prop, s.Right()) < .35f);
        CHECK(Dot(prop, s.aimDir) > 1.f);
        Tap(s, VK_F5);
        CHECK(Len(s.aimPoint - center) < .001f);
        s.GrantAll();
        s.Select(Rifle);
        s.Fire();
        CHECK(s.bots[0].health == 5);
    }
}

void KeepCharacterOnScreen()
{
    Simulation s;
    s.InitWorld();
    const float halfFov=std::tan(28*PI/180);
    for(float distance:{4.65f,5.45f,6.75f,9.f,11.f}) {
        for(float height:{0.f,.55f,2.f,7.f,12.f}) {
            for(int j=-160;j<=160;++j) {
                s.pitch=std::clamp(j*.01f,-PI/2,PI/2);
                s.player.y=height;
                s.cameraDistance=distance;
                s.SyncCamera();
                CHECK(s.camEye.y>=.229f);
                const V3 up=Cross(s.Right(),s.aimDir);
                const V3 center=s.player+s.BodyOffset-s.camEye;
                CHECK(s.bodyOpacity>=0 && s.bodyOpacity<=1);
                if(height==0 && std::abs(s.pitch)>1.56f) {
                    CHECK(Len(center)<s.BodyRadius && s.bodyOpacity==0);
                }
                if(s.bodyOpacity<.999f) continue;
                const float depth=Dot(center,s.aimDir);
                const float heightOnScreen=Dot(center,up);
                const float lower=heightOnScreen+halfFov*depth;
                const float upper=halfFov*depth-heightOnScreen;
                const float extent=s.BodyRadius*std::sqrt(1+halfFov*halfFov);
                CHECK(upper>extent && lower>extent);
                for(float z:{-.3f,.57f}) {
                    const V3 foot=s.player+V3{0,.04f,z}-s.camEye;
                    CHECK(Dot(foot,up)+Dot(foot,s.aimDir)*halfFov>0);
                }
            }
        }
    }
    s.InitWorld();
    const float start=Len(s.camEye-s.BodyOffset);
    s.inputFrame.mouseDy=-640;
    s.Step(Tick);
    CHECK(Len(s.camEye-s.BodyOffset)<start-1.f);
    const float peak=s.aimDir.y;
    s.inputFrame.mouseDy=1;
    s.Step(Tick);
    CHECK(s.aimDir.y<peak);
    s.inputFrame={};
    s.inputFrame.keysDown[VK_CONTROL]=true;
    s.inputFrame.wheel=WHEEL_DELTA;
    s.Step(Tick);
    CHECK(s.cameraDistance<6.75f && s.weapon==Hammer);
    for(bool first:{true,false}) {
        s.InitWorld();
        s.firstPerson=first;
        s.inputFrame.mouseDy=-1050;
        s.Step(Tick);
        CHECK(s.aimDir.y>.99999f && s.WorldAim().y>.99999f);
        s.inputFrame.mouseDy=1050;
        s.Step(Tick);
        CHECK(s.aimDir.y<-.99999f && s.WorldAim().y<-.99999f);
        CHECK(Len(s.aimPoint-s.player)<.001f);
        s.inputFrame={};
        s.GrantAll();
        s.Select(Grenade);
        s.Fire();
        for(int j=0;j<30;++j) s.Step(Tick);
        CHECK(s.player.y>4 && std::hypot(s.player.x,s.player.z)<.001f);
    }
}

void HookStages()
{
    using Stage = HookLine::Stage;
    Simulation s;
    s.InitWorld();
    s.inputFrame.mouseDown[1] = true;
    s.Step(Tick);
    CHECK(s.hook.stage == Stage::Flying && s.player.z == 0);
    const V3 direction = s.hook.direction;
    s.inputFrame.mouseDx = 280;
    s.Step(Tick);
    s.inputFrame.mouseDx = 0;
    CHECK(LenSq(direction - s.hook.direction) == 0);
    for(int i=0;i<24;++i) s.Step(Tick);
    CHECK(s.hook.Attached() && s.hook.anchor == 0);
    CHECK(s.player.z < 0);
    CHECK(s.bots[0].pos.z > s.bots[0].spawn.z+1.0f);
    CHECK(std::abs(Len(s.hook.point-s.bots[0].pos-s.BodyOffset)-s.BodyRadius)<.001f);
    const V3 anchored = s.hook.point;
    s.inputFrame = {};
    s.Step(Tick);
    CHECK(s.hook.stage == Stage::Returning && s.hook.point.z>anchored.z);
    for(int i=0;i<40;++i) s.Step(Tick);
    CHECK(!s.hook.Visible());
    const V3 rest=s.bots[0].pos;
    for(int i=0;i<240;++i) s.Step(Tick);
    CHECK(Len(s.bots[0].pos-rest)<.001f);
    CHECK(Len(s.bots[0].pos-s.bots[0].spawn)>1.f);
    s.bots[0].alive=false;
    s.bots[0].respawn=3;
    for(int i=0;i<360;++i) s.Step(Tick);
    CHECK(s.bots[0].alive && LenSq(s.bots[0].pos-s.bots[0].spawn)==0);

    s.InitWorld();
    s.pitch = .17f;
    s.inputFrame.mouseDown[1] = true;
    for(int i=0;i<120;++i) s.Step(Tick);
    CHECK(s.hook.stage==Stage::Spent && !s.hook.Visible());
    CHECK(LenSq(s.player)==0);
    s.inputFrame = {};
    s.Step(Tick);
    s.pitch = -.47f;
    s.inputFrame.mouseDown[1] = true;
    for(int i=0;i<12;++i) s.Step(Tick);
    CHECK(s.hook.Attached() && s.hook.anchor<0 && std::abs(s.hook.point.y)<.001f);
    for(int i=0;i<210;++i) s.Step(Tick);
    CHECK(s.hook.Attached() && s.hook.anchor<0);
    s.InitWorld();
    s.inputFrame.mouseDown[1]=true;
    for(int i=0;i<48 && !s.hook.Attached();++i) s.Step(Tick);
    CHECK(s.hook.Attached() && s.hook.anchor==0);
    for(int i=0;i<142;++i) s.Step(Tick);
    CHECK(s.hook.Attached());
    for(int i=0;i<4;++i) s.Step(Tick);
    CHECK(!s.hook.Attached() && s.hook.anchor==-1);
    for(int i=0;i<240;++i) s.Step(Tick);
    CHECK(s.hook.stage==Stage::Spent);
    s.inputFrame={};
    s.Step(Tick);
    CHECK(s.hook.stage==Stage::Idle);
}

void RoundBodies()
{
    for(int hz:{30,60,120,240}) {
        Simulation s;
        s.InitWorld();
        s.pickups.clear();
        s.bots.resize(1);
        Bot &b=s.bots[0];
        const float dt=1.f/hz;
        s.player=b.pos+V3{0,2.1f,0};
        s.grounded=s.doubleJump=false;
        s.velocity={0,-5,0};
        // Land squarely on a head while holding a hook and spamming space.
        s.inputFrame.mouseDown[1]=true;
        s.hook.stage=HookLine::Stage::Attached;
        s.hook.anchor=0;
        for(int i=0;i<2*hz && !s.grounded;++i) {
            s.inputFrame.keysPressed[VK_SPACE]=(i%2)==0;
            s.Step(dt);
            CHECK(!s.grounded || s.player.y==0);
            CHECK(!s.doubleJump || s.grounded);
            CHECK(s.player.y<=2.101f && s.velocity.y<.5f);
            CHECK(Len(s.player-b.pos)>2*s.BodyRadius-.001f);
        }
        CHECK(s.grounded && s.doubleJump && s.player.y==0);
        CHECK(std::hypot(s.player.x-b.pos.x,s.player.z-b.pos.z)>1.7f);
        s.InitWorld();
        s.pickups.clear();
        s.bots.resize(2);
        s.bots[0].pos={0,0,-2};
        s.bots[1].pos={0,0,-3.73f};
        s.inputFrame.keysDown['W']=true;
        for(int n=0;n<hz/2;++n) {
            s.Step(dt);
            CHECK(Len(s.player-s.bots[0].pos)>1.719f);
            CHECK(Len(s.bots[0].pos-s.bots[1].pos)>1.719f);
        }
        CHECK(s.bots[1].pos.z<-4.f && s.bots[0].pos.z<-2.4f);
    }
}

void MovementResponse()
{
    for(int fps : {30,60,120,240}) {
        Simulation s;
        s.InitWorld();
        s.bots.clear();
        s.pickups.clear();
        const float dt=1.f/fps;
        s.inputFrame.keysDown['D']=true;
        for(int i=0;i<fps/2;++i) s.Step(dt);
        CHECK(std::abs(s.velocity.x-tuning::GroundSpeed)<.001f);
        CHECK(std::abs(s.player.x-9.48f)<.10f);
        s.inputFrame={};
        s.Step(.02f);
        CHECK(std::abs(s.velocity.x-tuning::GroundSpeed*.5f)<.001f);
        s.inputFrame.keysPressed[VK_SPACE]=true;
        s.Step(dt);
        CHECK(s.velocity.x>tuning::AirSpeed*.9f);
        s.inputFrame={};
        float top=s.player.y;
        for(int i=0;i<fps*2;++i) {
            s.Step(dt);
            top=std::max(top,s.player.y);
        }
        CHECK(top>7.1f && top<7.42f && s.grounded);
        std::printf("%d Hz: jump %.3f, stop %.3f\n",fps,top,s.player.x);
    }
}

void HammerMotion()
{
    for(bool fp : {false,true}) {
        const auto idle=motion::SampleHammer(0,0,fp);
        const auto end=motion::SampleHammer(motion::SwingTime,0,fp);
        CHECK(std::abs(idle.palm.x+end.palm.x)<.0001f);
        CHECK(std::abs(idle.Head().x+end.Head().x)<.0001f);
        V3 last=idle.Head();
        for(int i=0;i<=320;++i) {
            const auto pose=motion::SampleHammer(.001f*i,0,fp);
            CHECK(std::abs(Dot(pose.axis,pose.across))<.001f);
            CHECK(std::abs(Len(pose.across)-1.f)<.001f);
            CHECK(Len(pose.Head()-last)<.12f);
            last=pose.Head();
            if(!fp) {
                CHECK(Len(pose.Head())>1.24f);
                CHECK(pose.Tail().y>-.98f);
            }
        }
    }
    Simulation s;
    s.InitWorld();
    s.player=s.bots[0].pos+V3{0,0,2.3f};
    s.SyncCamera();
    s.Fire();
    CHECK(s.hammerFromLeft && s.bots[0].health==10);
    s.Step(.10f);
    CHECK(s.bots[0].health==10);
    s.Step(.03f);
    CHECK(s.bots[0].health==7 && s.bots[0].pos.y>0);
    for(int j=0;j<40;++j) s.Step(Tick);
    s.Fire();
    CHECK(!s.hammerFromLeft);
}

void Inventory()
{
    Simulation s;
    s.InitWorld();
    CHECK(s.ammo==Simulation::SpawnAmmo && s.Owns(Hammer) && s.Owns(Gun));
    for(int i=Shotgun;i<WeaponCount;++i) {
        CHECK(!s.Owns(i));
        s.Select(i);
        CHECK(s.weapon==Hammer);
    }
    s.inputFrame.wheel=WHEEL_DELTA;
    s.Step(.01f);
    CHECK(s.weapon==Gun);
    s.Step(.01f);
    CHECK(s.weapon==Hammer);
    s.inputFrame={};
    s.player=s.pickups[1].pos;
    s.Step(.01f);
    CHECK(s.Owns(Grenade) && s.weapon==Grenade && s.ammo[Grenade]==10);
    s.SpawnPlayer();
    CHECK(s.ammo==Simulation::SpawnAmmo && !s.Owns(Grenade));
}

void CloseRangeAndPickups()
{
    Simulation s;
    for(int w = Hammer; w < WeaponCount; ++w)
    {
        s.InitWorld();
        s.GrantAll();
        s.Select(w);
        if(Melee(w) || w==Flamer || w==Cryo)
        {
            s.inputFrame.mouseDown[1] = true;
            for(int i = 0; i < 96; ++i)
                s.Step(Tick);
            const float distance = Len(s.player - s.bots[0].pos);
            CHECK(s.hook.Attached() && distance >= 2 * s.BodyRadius - .001f && distance < 3);
            s.inputFrame = {};
            s.Step(Tick);
            CHECK(!s.hook.Attached());
        }
        else if(w == Shotgun)
            Tap(s, VK_F5);
        s.Fire();
        for(int i = 0; i < 100; ++i)
            s.Step(Tick);
        CHECK(s.bots[0].health < 10);
    }
    s.InitWorld();
    for(Pickup& p : s.pickups)
    {
        s.player = p.pos;
        s.health = 7;
        s.Step(Tick);
        CHECK(!p.visible && p.timer > 0);
        if(p.type == PickupType::WeaponItem)
            CHECK(s.weapon == p.weapon && s.ammo[s.weapon] == MaxAmmo(s.weapon));
        if(p.type == PickupType::ArmorItem)
            CHECK(s.armor > 0);
        if(p.type == PickupType::HealthItem)
            CHECK(s.health == 10);
    }
    s.player = {};
    for(int i = 0; i < 125; ++i)
        s.Step(.1f);
    for(const Pickup& p : s.pickups)
        CHECK(p.visible);
}

} // namespace

int main()
{
    HookHints();
    SoloMatches();
    DevicesAndAI();
    CameraAndControls();
    AlternateViews();
    VerticalContacts();
    StaticTargetsAndFeedback();
    OrbitAndParallax();
    KeepCharacterOnScreen();
    HookStages();
    RoundBodies();
    MovementResponse();
    HammerMotion();
    CloseRangeAndPickups();
    Inventory();
    std::puts("Simulation checks passed");
}
