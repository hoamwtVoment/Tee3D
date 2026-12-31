#include "Art.h"

namespace ninslash::art {
namespace {

void Scatter(Renderer &r, const Effect &effect)
{
    const bool spawn = effect.kind==EffectKind::Spawn;
    const bool pop = effect.kind==EffectKind::Frag;
    const bool impact = effect.kind==EffectKind::Hit;
    const float lifetime = impact ? .31f : .66f;
    const float t = effect.age/lifetime;
    if(t>=1) return;
    const float radius = impact ? .94f : (pop ? 2.2f : 1.68f);
    const int count = impact ? 7 : (pop ? 25 : 13);
    const Color team = Sand.body;
    const V3 at = effect.pos;
    const V3 x = r.cameraRight, y = r.cameraUp;
    if(!impact) {
        const float ring = radius*(.61f+2*t);
        Color c = Color::Hex(0xfff1b5);
        c.a = (1-t)*(1-t)*.8f;
        r.Mark(Decal::Ring,{at.x,.015f,at.z},{ring,0,0},{0,0,ring},c,.055f-.042f*t);
    }
    if(pop) {
        Color c = team;
        c.a = .9f*(1-t);
        r.Mark(Decal::Halo,at,x*(radius*2),y*(radius*2),c);
    }
    for(int k=0;k<count;++k) {
        const float a = k*2.39996f+effect.pos.x;
        const V3 out = x*std::cos(a)+y*std::sin(a);
        const V3 tangent = y*std::cos(a)-x*std::sin(a);
        const float speed = .7f+.3f*std::sin(k*1.43f);
        float reach = radius*(.27f+speed*(2*t-t*t));
        if(spawn) reach = radius*(1.31f-.66f*t);
        V3 p = at+out*reach - r.cameraForward*(impact?.19f:.63f);
        p.y += (spawn ? t*.89f : (.89f*t-1.57f*t*t))*radius;
        if(p.y<.02f) continue;
        const float size = (impact?.38f:.63f)*(.65f+.35f*speed)*(1-.73f*t);
        if(pop && k%3) {
            const float d = size*(1-t);
            r.Draw(r.puff,Pose(p,{d,d,d}),k%2 ? team : Mix(team,{},.50f),0,Paint::Flat);
        } else {
            const Decal kind = impact || pop ? Decal::Spark : Decal::Glint;
            const Color c = Color::Hex(k%2 ? 0xffce45 : 0xfff1a6,1-t*t);
            r.Mark(kind,p,out*size,tangent*size,c);
        }
    }
}

} // namespace

void DrawEffects(Renderer &r, const Simulation &game)
{
    for(const auto &t:game.tracers) {
        const float u=std::clamp(t.age/Tracer::Lifetime,0.f,1.f);
        const V3 a=Lerp(t.start,t.end,u*u);
        Rod(r,a,t.end,.032f*(1-u),Color::Hex(0xffe09a),0,Paint::Flat);
    }
    for(const auto &shot : game.shots) {
        V3 p = shot.pos;
        V3 along = Normalize(shot.vel);
        if(shot.owner<0) {
            Rod(r,p-along*.66f,p,.14f,Color::Hex(0xff4025),.014f,Paint::Flat);
            Oval(r,p,{.24f,.24f,.24f},Color::Hex(0xffdc78),.015f);
            continue;
        }
        if(module::Valid(shot.weapon)) {
            constexpr uint32_t hues[]={0xffbe57,0xff5532,0x3feaff,0x71ff7a,0xc687ff,0xffcd3d};
            const auto c=Color::Hex(hues[module::Frame(shot.weapon)%6]);
            const float d=module::Tip(shot.weapon)==1 ? .095f : .163f;
            Rod(r,p-along*.45f,p,d,c,.011f,Paint::Flat);
            r.Mark(Decal::Halo,p,r.cameraRight*.6f,r.cameraUp*.6f,c);
            continue;
        }
        if(shot.weapon>=ArcPistol) {
            const float a=shot.life*21;
            const V3 u=r.cameraRight*std::cos(a)+r.cameraUp*std::sin(a);
            const V3 v=r.cameraUp*std::cos(a)-r.cameraRight*std::sin(a);
            const bool fire=shot.weapon==Flamer,ice=shot.weapon==Cryo;
            const Color tint=Color::Hex(ice ? 0x74ebff : shot.weapon==Bouncer ? 0x75ff72 :
                                        shot.weapon==Cluster ? 0xc692ff : 0xff9139);
            if(shot.weapon==Shuriken || shot.weapon==Boomerang) {
                DrawWeaponModel(r,shot.weapon,p,u,v,shot.weapon==Shuriken ? .45f : .68f);
            } else if(shot.weapon==SawLauncher) {
                for(int i=0;i<5;i++) {
                    const V3 spoke=(u*std::cos(i*PI/5)+v*std::sin(i*PI/5))*.34f;
                    Rod(r,p-spoke,p+spoke,.099f,Color::Hex(0xeaeef4),.015f);
                }
                Rod(r,p-r.cameraForward*.05f,p+r.cameraForward*.05f,.47f,Color::Hex(0xa5aab6),.02f);
            } else if(shot.weapon==Harpoon) {
                Rod(r,p-along*.9f,p,.084f,Color::Hex(0xe1e9ea),.01f);
                for(float sign:{-1.f,1.f})
                    Rod(r,p,p-along*.26f+r.cameraUp*(sign*.11f),.067f,Color::Hex(0xc93121),.01f);
            } else if(fire || ice) {
                const float d=.22f+shot.life*(fire ? 2.f : .97f);
                Oval(r,p,{d,d,d},tint,0,fire ? Paint::Fireball : Paint::Flat);
                r.Mark(Decal::Halo,p,u*(d*2.3f),v*(d*2.3f),tint);
            } else {
                if(shot.explosive) Rod(r,p-along*.53f,p,.231f,Color::Hex(0x414255),.02f);
                Oval(r,p,{.25f,.25f,.25f},tint,0,Paint::Flat);
                r.Mark(Decal::Halo,p-along*.39f,u,v,tint);
            }
            continue;
        }
        if(shot.explosive) {
            const float a = shot.life*9.f;
            V3 u = r.cameraRight*std::cos(a)+r.cameraUp*std::sin(a);
            V3 v = r.cameraUp*std::cos(a)-r.cameraRight*std::sin(a);
            Picture(r,"weapon_grenade_projectile",p,u*.63f,v*.63f);
        } else {
            Rod(r,p-along*.275f,p,.114f,Color::Hex(0xffdf82),.018f,Paint::Flat);
        }
        for(int j=1;j<=(shot.explosive?9:5);++j) {
            if(shot.life<j*.011f) continue;
            const float d = shot.explosive ? .28f-.022f*j : .115f-.017f*j;
            const V3 tail=p-along*(j*.31f+.14f);
            r.Draw(r.puff,Pose(tail,{d,d,d}),Color::Hex(0xf9efce),0,Paint::Flat);
        }
    }
    for(const Beam &beam : game.beams) DrawBeam(r,beam);
    for(const Effect &fx : game.effects) {
        if(fx.kind==EffectKind::Burst) DrawBurst(r,fx,game.arena.SurfaceBelow(fx.pos));
        else Scatter(r,fx);
    }
}

} // namespace ninslash::art
