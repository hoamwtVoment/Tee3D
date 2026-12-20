#include "Art.h"
#include "Visibility.h"

namespace tee::art {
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
    const Visibility view(r);
    for(const auto &t:game.tracers) {
        const float u=std::clamp(t.age/Tracer::Lifetime,0.f,1.f);
        const V3 a=Lerp(t.start,t.end,u*u);
        Rod(r,a,t.end,.032f*(1-u),Color::Hex(0xffe09a),0,Paint::Flat);
    }
    for(const auto &shot : game.shots) {
        V3 p = shot.pos;
        if(!view.Contains(p,3.5f)) continue; // Includes the projectile trail.
        V3 along = Normalize(shot.vel);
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
        if(fx.kind==EffectKind::Burst) {
            // Includes the ground glow, debris and the pressure ring.
            if(view.Contains(fx.pos,12.f)) DrawBurst(r,fx,game.arena.SurfaceBelow(fx.pos));
        } else if(view.Contains(fx.pos,6.f) ||
                  (fx.kind!=EffectKind::Hit && view.Contains({fx.pos.x,.015f,fx.pos.z},4.f))) {
            Scatter(r,fx);
        }
    }
}

} // namespace tee::art
