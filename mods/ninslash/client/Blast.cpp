#include "Art.h"
#include "Tuning.h"

namespace ninslash::art {
namespace {

float Unit(float t) { return std::clamp(t,0.f,1.f); }
float Out(float t) { t=Unit(t); return t*(2-t); }

// Fixed spherical samples keep the burst stable while orbiting the camera.
// Ground impacts fan upward; higher impacts radiate below the centre too.
V3 Plume(int i, int count, float height)
{
    const float low=std::max(-1.f,.03f-height*.53f);
    const float y=low+(1-low)*(i+.5f)/count;
    const float r=std::sqrt(1-y*y);
    const float a=i*2.399963f+height*.7f;
    return {r*std::cos(a),y,r*std::sin(a)};
}

void Flare(Renderer &r, V3 p, V3 dir, float width, float length, Color c)
{
    const M4 model=Mul(Mul(Scale(width,width,length),AlignZ(dir)),Translate(p+dir*(length*.5f)));
    r.Draw(r.spike,model,c,0,Paint::Fireball);
}

void Fire(Renderer &r, V3 at, float age,float floor)
{
    constexpr float duration=.4f;
    if(age>=duration) return;
    const float t=age/duration;
    const float bloom=.42f+.58f*Out(age/.095f);
    const float heat=bloom*(1-t*t);
    const V3 center=at+Up*(.28f+.96f*t);
    const Color hot=Mix({},Color::Hex(0xff8b37),t*t);
    const float size=3.2f*heat;
    Oval(r,center,{size,size*1.05f,size},hot,0,Paint::Fireball);
    // Uneven bright lobes around the core and longer pointed jets behind
    // them. These have real volume; turning around never reveals a card.
    for(int i=0;i<15;++i) {
        const V3 out=Plume(i,15,(at.y-floor));
        const float d=(1.18f+.34f*std::cos(1.5f*i))*heat;
        const V3 p=center+out*(.92f*heat+.78f*t);
        r.Draw(r.puff,Pose(p,{d,d*1.12f,d}),hot,0,Paint::Fireball);
        const float length=(2.5f+.84f*std::sin(3.84f*i))*heat;
        Flare(r,center+out*(.66f*heat),out,1.06f*heat,length,hot);
    }
    r.Mark(Decal::Halo,center,r.cameraRight*(size*2.4f),r.cameraUp*(size*2.4f),
           Color::Hex(0xff961b,.89f*heat));
}

void Smoke(Renderer &r, V3 at, float age,float floor)
{
    for(int i=0;i<24;++i) {
        const float speed=.5f+.5f*std::sin(i*3.74f);
        const float t=(age-(.065f+.091f*speed))/(.51f+.214f*speed);
        if(t<=0 || t>=1) continue;
        const V3 out=Plume(i,24,(at.y-floor));
        const float travel=(1.38f+2.49f*speed)*Out(t*1.51f);
        V3 p=at+out*travel+Up*(.2f+1.7f*t*t);
        const float d=(.98f+.53f*std::cos(i*1.43f))*Out(t*4)*(1-t*t);
        p.y=std::max(p.y,floor+.32f*d);
        const Color soot=Mix(Color::Hex(0x64606b),Color::Hex(0xaba7a5),.55f*speed+.39f*t);
        const Color c=Mix(Color::Hex(0xffae50),soot,Unit((age-.115f)*6.5f));
        r.Draw(r.puff,Pose(p,{d,d*1.08f,d}),c,0,Paint::Smoke);
        // A small secondary billow breaks the regular spherical silhouette.
        const V3 little=p+V3{out.z,.61f,-out.x}*(.39f*d);
        r.Draw(r.puff,Pose(little,V3{d,d,d}*.63f),c,0,Paint::Smoke);
    }
}

void Embers(Renderer &r, V3 at, float age,float floor)
{
    for(int i=0;i<32;++i) {
        const float speed=.5f+.5f*std::cos(4.78f*i);
        const float t=age/(.36f+speed*.29f);
        if(t>=1) continue;
        const V3 out=Plume(i,32,(at.y-floor)+.35f);
        const V3 p=at+out*((3.84f+speed*2.52f)*Out(t*1.5f))+Up*(.44f+1.67f*t-3.3f*t*t);
        if(p.y<floor+.04f) continue;
        const float scale=(1-t*t)*(.62f+.38f*speed);
        if(i%3) {
            const V3 dir=Normalize(out+Up*(.12f-t*t*1.2f));
            Flare(r,p-dir*(.67f*scale),dir,.22f*scale,.79f*scale,Color::Hex(0xffb74d));
        } else {
            const float a=i+age*8;
            const V3 x=r.cameraRight*std::cos(a)+r.cameraUp*std::sin(a);
            const V3 y=r.cameraUp*std::cos(a)-r.cameraRight*std::sin(a);
            r.Mark(Decal::Spark,p,x*(.62f*scale),y*(.62f*scale),Color::Hex(0xffe54d,1-t*t));
        }
    }
}

void PressureFront(Renderer &r, V3 at, float age,float floor)
{
    if(age>=.48f) return;
    const float alpha=1-Unit((age-.17f)/.31f);
    const float radius=tuning::BlastRadius*Out((age+.012f)/.37f);
    const V3 ground{at.x,floor+.032f,at.z};
    // A glowing shell also reads from below, from above, and on air bursts.
    const float height=radius*std::clamp(.58f+(at.y-floor)*.19f,.58f,1.f);
    Oval(r,at,{2*radius,2*height,2*radius},Color::Hex(0xffc246,.81f*alpha),0,Paint::Wave);
    if((at.y-floor)>=radius) return;
    const float footprint=std::sqrt(radius*radius-(at.y-floor)*(at.y-floor));
    auto ring=[&](float scale,float thickness,Color color) {
        const float span=footprint*2*scale/(.96f-thickness);
        r.Mark(Decal::Ring,ground,{span,0,0},{0,0,-span},color,thickness);
    };
    const float width=std::clamp(.115f/footprint,.018f,.065f);
    ring(.975f,width*3.1f,Color::Hex(0xff8026,.52f*alpha));
    ring(1,width,Color::Hex(0xfff5bd,.98f*alpha));
    ring(.82f,width*.53f,Color::Hex(0xffd067,.85f*alpha*alpha));
}

} // namespace

void DrawBurst(Renderer &r, const Effect &burst,float floor)
{
    const V3 at=burst.pos;
    const float age=burst.age;
    const float light=Unit(1-age/.38f)*Unit(1-(at.y-floor)/tuning::BlastRadius);
    if(light>0)
        r.Mark(Decal::Halo,{at.x,floor+.026f,at.z},{12,0,0},{0,0,-12},Color::Hex(0xff9724,.97f*light));
    Smoke(r,at,age,floor);
    Fire(r,at,age,floor);
    Embers(r,at,age,floor);
    PressureFront(r,at,age,floor);
}

} // namespace ninslash::art
