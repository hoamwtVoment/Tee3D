#include "Simulation.h"
#include "Tuning.h"

#include <cstdio>
#include <cstdlib>

namespace {
using namespace ninslash;
#define CHECK(condition) do { if(!(condition)) { \
    std::fprintf(stderr,"line %d: %s\n",__LINE__,#condition); std::exit(1); \
} } while(false)

Bot Target(V3 pos)
{
    Bot b;
    b.pos=b.spawn=pos;
    return b;
}

void ModularWeapons()
{
    for(int w=FirstModule;w<AllWeapons;w++) {
        CHECK(module::Recipe(module::Frame(w),module::Tip(w))==w);
        Simulation s;
        s.InitWorld();
        s.Install({w});
        s.Select(w);
        CHECK(s.weapon==w && s.ammo[w]==MaxAmmo(w));
        if(Melee(w)) {
            s.bots[0].pos={0,0,-1.9f};
            s.pitch=0;
            s.SyncCamera();
        }
        s.inputFrame.mousePressed[0]=true;
        if(module::Charged(w)) {
            s.inputFrame.mouseDown[0]=true;
            for(int n=0;n<110;n++) s.Step(.01f);
            CHECK(s.bots[0].health==10 && s.charge>0 && s.ammo[w]==MaxAmmo(w));
            s.inputFrame={};
        }
        s.Step(.01f);
        s.inputFrame={};
        for(int n=0;n<55;n++) s.Step(.01f);
        CHECK(s.bots.front().health<10);
        CHECK(s.ammo[w]==(Melee(w) ? -1 : MaxAmmo(w)-1));
        s.Install({});
        CHECK(s.weapon==Hammer && !s.Owns(w));
        s.Install({w});
        CHECK(s.ammo[w]==(Melee(w) ? -1 : MaxAmmo(w)-1));
        s.SpawnPlayer();
        CHECK(s.Owns(w) && s.ammo[w]==MaxAmmo(w));
    }
    Simulation s;
    s.InitWorld();
    s.bots.push_back(Target({0,0,-13}));
    const int rail=module::Recipe(0,6);
    s.Install({rail,FirstModule,FirstSpin});
    s.Select(Gun);
    s.inputFrame.wheel=WHEEL_DELTA;
    s.ReadControls();
    CHECK(s.weapon==rail);
    s.ReadControls();
    CHECK(s.weapon==FirstModule);
    s.inputFrame.wheel=-WHEEL_DELTA;
    s.ReadControls();
    CHECK(s.weapon==rail);
    s.inputFrame={};
    s.Select(rail);
    s.Fire();
    s.UpdateProjectiles(.25f);
    CHECK(s.bots[0].health<10 && s.bots.back().health<10);
}

void NinslashWeapons()
{
    Simulation s;
    auto fire=[&](Weapon w) {
        s.InitWorld();
        s.GrantAll();
        s.Select(w);
        s.Fire();
    };
    fire(ArcPistol);
    CHECK(s.bots[0].health==8);
    s.bots.push_back(Target({2,0,-10}));
    s.fireCooldown=0;
    s.Fire();
    CHECK(s.bots.back().health==8.5f);
    fire(Harpoon);
    s.UpdateProjectiles(.2f);
    CHECK(s.bots.front().velocity.z>20 && s.bots.front().velocity.y>0);
    fire(Cryo);
    s.UpdateProjectiles(.27f);
    CHECK(s.bots.front().chill>0 && s.ammo[Cryo]==39);
    fire(Cluster);
    s.UpdateProjectiles(.3f);
    CHECK(s.shots.size()==5 && s.shots.front().weapon==Shuriken);
    fire(Boomerang);
    CHECK(s.ammo[Boomerang]==9);
    s.UpdateProjectiles(1.f);
    CHECK(s.shots.empty() && s.ammo[Boomerang]==10);
    for(auto w:{Bouncer,SawLauncher}) {
        fire(w);
        s.shots[0].pos={0,.2f,0};
        s.shots[0].vel={0,-10,0};
        s.UpdateProjectiles(.05f);
        CHECK(s.shots.size()==1 && s.shots[0].bounces==1 && s.shots[0].vel.y>0);
    }
    for(int w=ArcPistol;w<WeaponCount;w++) {
        s.InitWorld();
        s.GrantAll();
        s.inputFrame.keysPressed[WeaponKeys[w]]=true;
        s.Step(.01f);
        CHECK(s.weapon==w);
        s.Fire();
        CHECK(s.ammo[w]==(Melee(w) ? -1 : MaxAmmo(w)-1));
    }
}

void Laser()
{
    Simulation s;
    s.InitWorld();
    s.GrantAll();
    s.Select(Rifle);
    s.Fire();
    CHECK(s.bots[0].health==5 && s.beams.size()==1 && !s.beams[0].reflects);
    s.Step(.16f);
    CHECK(s.beams.size()==1 && s.bots[0].health==5);
    s.fireCooldown=0;
    s.Fire();
    CHECK(!s.bots[0].alive && s.kills==1);
    for(bool first:{false,true}) {
        s.InitWorld();
        s.firstPerson=first;
        s.bots.clear();
        s.pickups.clear();
        s.GrantAll();
        s.Select(Rifle);
        s.pitch=-.32f;
        s.SyncCamera();
        s.Fire();
        CHECK(s.beams.size()==1 && s.beams[0].reflects);
        const auto in=s.beams[0];
        CHECK(in.b.y==0 && in.a.y>0);
        CHECK(Len(in.b-s.aimPoint)<.0001f);
        s.Step(tuning::BounceTime-.001f);
        CHECK(s.beams.size()==1);
        s.Step(.0011f);
        CHECK(s.beams.size()==2 && !s.beams[1].reflects);
        const auto out=s.beams[1];
        const V3 a=Normalize(in.b-in.a), b=Normalize(out.b-out.a);
        CHECK(Len(in.b-out.a)<.0001f && b.y>0);
        CHECK(Len(b-V3{a.x,-a.y,a.z})<.0001f);
        CHECK(std::abs(Len(in.a-in.b)+Len(out.a-out.b)-tuning::LaserTravel)<.0002f);
        s.Step(.5f);
        CHECK(s.beams.empty());

        // Enter the path after firing: the reflected segment must do a new trace.
        s.fireCooldown=0;
        s.Fire();
        s.Step(.1f);
        s.bots.push_back(Target(in.b+b*(Simulation::BodyOffset.y/b.y)-Simulation::BodyOffset));
        CHECK(s.bots[0].health==10);
        s.Step(.06f);
        CHECK(s.bots[0].health==5 && s.beams.size()==2);
        CHECK(std::abs(Len(s.beams[1].b-s.bots[0].pos-s.BodyOffset)-s.BodyRadius)<.001f);
        s.Step(.5f);
        CHECK(s.beams.empty() && s.bots[0].health==5);
    }
    // A miss beyond the edge of the plate must not bounce off empty space.
    s.InitWorld();
    s.player.z=-197;
    s.pitch=-.12f;
    s.GrantAll();
    s.Select(Rifle);
    s.SyncCamera();
    s.Fire();
    CHECK(s.beams.size()==1 && !s.beams[0].reflects && s.beams[0].b.y<0);
}

void Shock()
{
    Simulation s;
    s.player.z=1.4f;
    s.bots={Target({-1.4f,0,0}),Target({0,0,-3.3f}),Target({6,0,0}),Target({1.4f,0,0})};
    s.bots[3].alive=false;
    s.bots[3].respawn=2;
    s.shots.push_back({{0,0,0},{0,-1,0},0,1,0,Grenade,true});
    s.UpdateProjectiles(.01f);
    CHECK(s.shots.empty() && s.effects.front().kind==EffectKind::Burst);
    CHECK(s.health==7 && !s.grounded && s.velocity.z>10 && s.velocity.y>10);
    CHECK(s.bots[0].velocity.x<-10 && s.bots[0].velocity.y>10);
    CHECK(s.bots[0].health==4 && s.bots[1].health<10 && s.bots[1].health>4);
    CHECK(Len(s.bots[0].velocity)>Len(s.bots[1].velocity) && s.bots[1].velocity.z<0);
    CHECK(LenSq(s.bots[2].velocity)==0 && s.bots[2].health==10);
    CHECK(LenSq(s.bots[3].velocity)==0);
    s.Step(.12f);
    CHECK(s.player.z>2.8f && s.player.y>.9f && s.bots[0].pos.x<-2.8f);
    for(int k=0;k<120;++k) s.Step(1.f/120);
    CHECK(s.effects.empty() && s.bots[0].health==4 && s.health==7);
    // No NaNs or dead zone for a fuse expiring at the centre of a body.
    s.InitWorld();
    s.shots.push_back({s.BodyOffset,{},0,.00001f,0,Grenade,true});
    s.UpdateProjectiles(.02f);
    CHECK(s.velocity.y>25 && std::isfinite(s.velocity.y));
}

void Scatter()
{
    for(bool instant:{true,false}) {
        Simulation s;
        s.InitWorld();
        s.GrantAll();
        s.rules.shotgunHitscan=instant ? 1.f : 0.f;
        s.Select(Shotgun);
        s.Fire();
        CHECK(s.shots.size()==(instant ? 0 : 5));
        CHECK(s.tracers.size()==(instant ? 5 : 0));
        CHECK((s.bots[0].health<10)==instant);
        s.UpdateProjectiles(.45f);
        CHECK(s.tracers.empty() && s.bots[0].health<10);
    }
    Simulation s;
    s.InitWorld();
    s.arena.id=ArenaId::DM1;
    s.arena.solids.push_back({{-2,0,-5},{2,6,-4}});
    s.SyncCamera();
    s.GrantAll();
    s.Select(Shotgun);
    s.Fire();
    CHECK(s.bots[0].health==10);
    for(const auto &line:s.tracers) CHECK(line.end.z>=-4.01f);
}

void TriggerResponse()
{
    for(int hz:{30,50,60,120,240}) {
        Simulation s;
        s.InitWorld();
        s.bots.clear();
        s.GrantAll();
        s.Select(Flamer);
        s.inputFrame.mouseDown[0]=true;
        for(int i=0;i<2*hz;++i) s.Step(1.f/hz);
        // Nominal interval is 95 ms. First shot is at the first frame.
        const int expected=1+int((2.f-1.f/hz)/.095f);
        CHECK(MaxAmmo(Flamer)-s.ammo[Flamer]==expected);
    }
    Simulation s;
    auto tap=[&](float remaining) {
        s.InitWorld();
        s.GrantAll();
        s.Select(Shotgun);
        s.fireCooldown=remaining;
        s.inputFrame.mousePressed[0]=true;
        s.Step(.01f);
        s.inputFrame={};
        CHECK(s.ammo[Shotgun]==MaxAmmo(Shotgun));
    };
    tap(.075f);
    for(int i=0;i<80;i++) s.Step(.01f);
    CHECK(s.ammo[Shotgun]==MaxAmmo(Shotgun)-1);
    tap(.12f);
    s.Step(.07f);
    s.Step(.07f);
    CHECK(s.ammo[Shotgun]==MaxAmmo(Shotgun));
    tap(.07f);
    s.Select(Gun);
    s.Step(.08f);
    CHECK(s.ammo[Gun]==MaxAmmo(Gun) && s.ammo[Shotgun]==MaxAmmo(Shotgun));
    tap(.045f);
    s.CancelTrigger();
    s.Step(.05f);
    CHECK(s.ammo[Shotgun]==MaxAmmo(Shotgun));
    s.InitWorld();
    s.GrantAll();
    s.bots[0].health=1;
    s.Select(Rifle);
    s.Fire();
    CHECK(s.kills==1 && s.fragFlash>0 && s.hitConfirm>0);
    s.shots.push_back({{1.8f,1,0},{-30,0,0},0,1,-1,Gun});
    s.Step(.05f);
    CHECK(s.threatDirection.x>.99f && s.threatTime>0 && s.hurtFlash>0);
    for(int i=0;i<80;i++) s.Step(.01f);
    CHECK(!s.threatTime && !s.fragFlash && !s.hitConfirm);
}

void Timing()
{
    for(int hz:{30,50,60,120,240}) {
        Simulation s;
        s.InitWorld();
        s.bots.clear();
        s.Select(Gun);
        s.pitch=0; // Keep the whole burst in flight above the floor.
        s.inputFrame.mouseDown[0]=true;
        for(int i=0;i<hz;++i) s.Step(1.f/hz);
        CHECK(s.ammo[Gun]==2 && s.shots.size()==8);
        CHECK(std::abs(Len(s.shots[0].vel)-2200*tuning::UnitsPerPixel)<.001f);
    }
    Simulation s;
    s.InitWorld();
    s.Select(Gun);
    s.rules.gunSpeed=1500;
    s.rules.gunFireDelay=200;
    s.Fire();
    CHECK(std::abs(s.fireCooldown-.2f)<.0001f && std::abs(Len(s.shots[0].vel)-1500*tuning::UnitsPerPixel)<.001f);
    s.InitWorld();
    s.bots.clear();
    s.GrantAll();
    s.Select(Grenade);
    s.firstPerson=true;
    s.pitch=0;
    s.SyncCamera();
    s.Fire();
    const V3 start=s.shots[0].pos;
    s.UpdateProjectiles(.2f);
    CHECK(s.shots.size()==1 && start.z-s.shots[0].pos.z>11.f && s.shots[0].pos.y<start.y);
}

void Gameplay(int fps,bool first)
{
    Simulation s;
    s.InitWorld();
    s.firstPerson=first;
    s.pitch=-1.36f;
    s.SyncCamera();
    s.GrantAll();
    s.Select(Grenade);
    s.Fire();
    const float dt=1.f/fps;
    float peak=0;
    for(int j=0;j<fps;++j) {
        s.Step(dt);
        peak=std::max(peak,s.player.y);
    }
    std::printf("%d Hz %s: blast jump %.2f, hp %.1f\n",fps,first?"FP":"TP",peak,s.health);
    CHECK(s.health<10 && peak>1.f && s.shots.empty());
    s.InitWorld();
    s.GrantAll();
    s.Select(Grenade);
    s.Fire();
    for(int j=0;j<fps/3;++j) s.Step(dt);
    CHECK(s.bots[0].health==4 && s.bots[0].pos.z<-10.6f && s.health==10);
}

} // namespace

int main()
{
    ModularWeapons();
    NinslashWeapons();
    Laser();
    Shock();
    Scatter();
    TriggerResponse();
    Timing();
    for(int fps:{30,60,120,240})
        for(bool first:{false,true})
            Gameplay(fps,first);
    std::puts("Impact checks passed");
}
