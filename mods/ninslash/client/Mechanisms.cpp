#include "Art.h"

namespace ninslash::art {

void DrawDevices(Renderer &r,const Arena &arena,float clock)
{
    const Color steel=Color::Hex(0x27344b),rim=Color::Hex(0x667797);
    const Color orange=Color::Hex(0xffb029), cyan=Color::Hex(0x40fff5);
    const Color red=Color::Hex(0xff2348), yellow=Color::Hex(0xffed75);
    constexpr V3 X{1,0,0},Z{0,0,1};
    auto box=[&](V3 p,V3 size,Color color) {
        r.Draw(r.block,Pose(p,size),color,0,Paint::Toon);
    };
    for(const auto &d:arena.devices) {
        const V3 p=d.at;
        if(Dot(p-r.eye,r.cameraForward)<-7) continue;
        const float h=d.halfLength,t=clock+d.phase;
        const bool live=d.Active(clock), blink=d.Warning(clock) && std::sin(t*21)>0;
        const Color lamp=live ? red : blink ? yellow : rim;
        const bool acid=d.kind==Device::Acid,belt=d.kind==Device::Belt;
        box(p+Up*.035f,{2.76f,.14f,2*h+.26f},steel);
        for(float side:{-1.f,1.f}) {
            const V3 edge=p+X*(1.27f*side);
            box(edge+Up*.115f,{.17f,.2f,2*h+.18f},rim);
            box(edge+Up*.22f,{.11f,.03f,2*h-.23f},acid ? Color::Hex(0xbaff24) :
                belt ? cyan : d.kind==Device::Saw ? orange : lamp);
        }
        if(acid) {
            box(p+Up*.125f,{2.4f,.15f,2*h},Color::Hex(0x61ea14));
            for(int i=0;i<18;i++) {
                const float phase=std::fmod(t*1.3f+i*.38f,1.f);
                const float s=.09f+.19f*(1-phase);
                const V3 at=p+V3{std::sin(i*34.f)*.95f,.2f+phase*phase*.38f,std::cos(4.f*i)*(h-.25f)};
                r.Draw(r.puff,Pose(at,{s,s,s}),i%2 ? Color::Hex(0xf0ff47) : Color::Hex(0xb6ff62),0);
            }
        } else if(belt) {
            const int count=int(h)+1;
            const float spacing=2*h/count;
            for(int i=0;i<count;++i) {
                const float z=(i+std::fmod(t*2,1.f))*spacing-h;
                if(std::abs(z)>h-.4f) continue;
                const V3 point=p+Up*.15f+Z*(z*d.direction);
                for(float side:{-1.f,1.f})
                    Rod(r,point+Z*(.31f*d.direction),point+X*(side*.87f)-Z*(.31f*d.direction),.19f,cyan,0);
            }
        } else if(d.kind==Device::Saw) {
            const V3 hub=d.Blade(clock);
            box(p+Up*.13f,{.41f,.14f,2*h},rim);
            Rod(r,hub-Up*.54f,hub+Up*.19f,.48f,orange,.015f);
            Rod(r,hub-Up*.1f,hub+Up*.1f,1.68f,Color::Hex(0xcedcec),.02f);
            Rod(r,hub+Up*.1f,hub+Up*.14f,1.12f,red,0);
            for(int i=0;i<12;i++) {
                const float a=t*8+i*PI/6;
                const V3 axis{std::cos(a),0,std::sin(a)};
                r.Draw(r.spike,Mul(Mul(Scale(.42f,.42f,.55f),AlignZ(axis)),Translate(hub+axis*.87f)),
                       Color::Hex(0xf4f8ff),.018f);
            }
        } else if(d.kind==Device::Flame) {
            const int n=int(h*2);
            for(int i=0;i<n;i++) {
                const V3 vent=p+Z*((i+.5f)*2*h/n-h);
                box(vent+Up*.14f,{1.91f,.11f,.42f},lamp);
                if(!live) continue;
                for(float side:{-.48f,.48f}) {
                    const float wave=t*13+side*7+i*2.8f;
                    const V3 base=vent+Up*.13f+X*side;
                    // The hot core stays at the nozzle. Smaller lobes drift
                    // sideways and cool as they rise out of the jet.
                    for(int j=0;j<4;j++) {
                        const float u=std::fmod(t*1.68f+i*.39f+side+1+j*.25f,1.f);
                        const float w=1.12f-u*.82f;
                        const V3 drift{.24f*std::sin(wave+u*3),0,.21f*std::cos(wave-u*5)};
                        const V3 at=base+Up*(.24f+u*(1.78f+.31f*std::sin(wave)))+drift*u;
                        r.Draw(r.puff,Pose(at,{w,w*1.46f,w}),Mix(yellow,red,u),0,Paint::Fireball);
                    }
                    const float spark=std::fmod(t*2.1f+side+1+i*.21f,1.f);
                    const V3 ember=base+V3{.41f*std::cos(wave),1.69f+1.25f*spark,.38f*std::sin(wave)};
                    r.Draw(r.puff,Pose(ember,{.11f,.21f,.11f}),yellow,0,Paint::Flat);
                }
            }
        } else {
            for(float side:{-1.f,1.f}) {
                const V3 base=p+Z*(side*h);
                box(base+Up*.64f,{.64f,1.28f,.47f},steel);
                box(base+Up*.99f,{.69f,.29f,.55f},lamp);
            }
            if(live) {
                const V3 mid=p+Up*.98f;
                Rod(r,mid-Z*h,mid+Z*h,.20f,red,0,Paint::Flat);
                Rod(r,mid-Z*h,mid+Z*h,.09f,Color::Hex(0xffefee),0);
            } else if(d.Warning(clock))
                Rod(r,p+Up*.14f-Z*h,p+Up*.14f+Z*h,.1f,orange,0);
        }
    }
}

} // namespace ninslash::art
