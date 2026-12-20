#pragma once

#include "Simulation.h"
#include <bit>

namespace tee::cuts {

enum class Layer { Ground, Wall, Air, Spark, Cleave };

struct Stroke {
    V3 start,end,side; // side is the half-width vector, not a camera axis
    float light,opacity;
    Layer layer;
};

inline float Noise(uint32_t k)
{
    uint32_t n=(k+1)*0x9e3779b9u;
    n=(n^(n>>16))*0x7feb352du;
    n=(n^(n>>15))*0x846ca68bu;
    return float((n^(n>>16))>>8)/16777216.f;
}

// Coordinates, event IDs and timing live in the arena. The camera only
// projects the finished ribbons. A replay or a spectator sees the same cuts.
template<class Emit>
void Field(const Arena &map,const Shrine &d,Emit emit)
{
    if(!d.Active() || d.age<Shrine::Open) return;
    constexpr V3 x{1,0,0},up{0,1,0},z{0,0,1};
    const float age=d.age-Shrine::Open;
    const uint32_t salt=std::bit_cast<uint32_t>(d.origin.x)^std::bit_cast<uint32_t>(d.origin.z)^
                        std::bit_cast<uint32_t>(d.yaw);
    // A large baseplate can extend beyond the open domain. Only emit
    // finite segments wholly inside it, regardless of viewer position.
    auto add=[&](Stroke stroke) {
        if(d.Contains(stroke.start) && d.Contains(stroke.end)) emit(stroke);
    };
    auto face=[&](V3 center,V3 u,V3 v,V3 normal,float w,float h,uint32_t id) {
        const bool floor=normal.y>0;
        const float span=map.id==ArenaId::Baseplate ? 15.f : floor ? 8.f : 9.f;
        const int nx=std::max(1,int(std::ceil(w/span)));
        const int ny=std::max(1,int(std::ceil(h/span)));
        for(int j=0;j<ny;++j) for(int i=0;i<nx;++i) {
            const uint32_t cell=salt+id*16411u+(i+j*nx)*41u;
            const float beat=age*(2.25f+Noise(cell)*1.4f)+Noise(cell+1);
            const float phase=beat-std::floor(beat);
            const uint32_t k=cell+uint32_t(beat)*1031u;
            const float a=w*((i+.15f+.7f*Noise(k+2))/nx-.5f);
            const float b=h*((j+.15f+.7f*Noise(k+3))/ny-.5f);
            const V3 root=center+u*a+v*b+normal*.032f;
            if(!d.Contains(root)) continue;
            const float theta=(floor ? 2*PI : 1.7f)*Noise(k+4)-(floor ? 0.f : .85f);
            const float c=std::cos(theta),s=std::sin(theta);
            const V3 axis=u*c+v*s,side=v*c-u*s;
            // Clip the two ends independently to the actual ledge. A cut
            // starts as a bright travelling edge, then leaves a dark seam.
            const float length=(.38f+.44f*Noise(k+5))*span;
            auto reach=[&](float sign) {
                const float du=(w*.5f-std::copysign(1.f,c)*a*sign)/std::max(.001f,std::abs(c));
                const float dv=(h*.5f-std::copysign(1.f,s)*b*sign)/std::max(.001f,std::abs(s));
                return std::min({du,dv,length});
            };
            const float left=reach(-1),right=reach(1);
            const float grow=std::min(1.f,phase*5);
            const float fade=std::min(1.f,(1-phase)*3);
            const float hot=std::max(0.f,1-phase*1.7f);
            const V3 start=root-axis*left,end=start+axis*((left+right)*grow);
            if(grow>.01f && fade>.01f) {
                add(Stroke{start,end,side*(.068f+.109f*hot),hot,fade,
                            floor ? Layer::Ground : Layer::Wall});
                // Split splinters leave the exact strike, not the view.
                if(phase<.56f && Noise(k+7)<.44f) {
                    for(int n=0;n<3;++n) {
                        const V3 dir=normal*(1.8f+Noise(k+8+n)*3.9f)+axis*(n-1.3f)+
                                     side*(Noise(k+11+n)*3-1.5f);
                        const V3 tip=root+dir*phase-up*(phase*phase*4);
                        add(Stroke{tip-dir*.072f,tip,side*.041f,1,hot,Layer::Spark});
                    }
                }
            }
            if(!floor) continue;
            // Bursts cross the air in independent horizontal and vertical
            // directions above each storey, including the lower valley.
            const float clock=age*4.2f+Noise(cell+19);
            const float t=clock-std::floor(clock);
            const uint32_t wind=cell+uint32_t(clock)*257u;
            if(t<.005f || t>.84f || Noise(wind+27)<.17f) continue;
            const V3 at=center+u*(w*((i+Noise(wind+20))/nx-.5f))+
                        v*(h*((j+Noise(wind+21))/ny-.5f))+up*(.54f+Noise(wind+22)*7.8f);
            if(!d.Contains(at)) continue;
            const float yaw=2*PI*Noise(wind+23);
            const V3 run=x*std::cos(yaw)+z*std::sin(yaw);
            const V3 travel=Normalize(run+up*(Noise(wind+24)*2.66f-1.33f));
            const V3 width=Normalize(Cross(Cross(travel,up),travel));
            const float size=2.4f+4.9f*Noise(wind+25);
            const float lead=std::min(1.f,t*3.6f);
            const float tail=std::clamp((t-.16f)*1.5f,0.f,1.f);
            const float power=std::min(1.f,(.84f-t)*2.2f);
            const V3 from=at+travel*(size*(2*tail-1)),to=at+travel*(size*(2*lead-1));
            add(Stroke{from,to,width*.138f,power,power,Layer::Air});
            add(Stroke{from,to,Cross(travel,width)*.093f,power,.66f*power,Layer::Air});
            if(Noise(wind+26)>.46f)
                add(Stroke{from+width*.27f,to+width*.13f,width*.062f,power,.81f*power,Layer::Air});
        }
    };
    if(map.id==ArenaId::Baseplate) {
        face({},x,z,up,2*map.halfWidth,2*map.halfDepth,1);
    } else {
        uint32_t id=1;
        for(const auto &box:map.solids) {
            const V3 p=(box.high+box.low)*.5f,span=box.high-box.low;
            face(p+up*(span.y*.5f),x,z,up,span.x,span.z,id++);
            for(float sign:{-1.f,1.f}) {
                face(p+x*(span.x*.5f*sign),z,up,x*sign,span.z,span.y,id++);
                face(p+z*(span.z*.5f*sign),x,up,z*sign,span.x,span.y,id++);
            }
        }
    }
}

// Wrap two staggered fans around the target's body. Position the strokes
// on tangent planes so near cuts cross the skin and far cuts are occluded.
// They share the five-Hz damage clock but never inflict extra hits.
template<class Emit>
void Cleave(V3 feet,int id,const Shrine &d,Emit emit)
{
    if(!d.Active() || d.age<Shrine::Open || !d.Contains(feet)) return;
    const float beat=(d.age-Shrine::Open)*5;
    const V3 body=feet+Simulation::BodyOffset;
    constexpr V3 up{0,1,0};
    for(int j=0;j<16;++j) {
        const float clock=beat-(j%4)*.135f;
        if(clock<0) continue;
        const float t=clock-std::floor(clock);
        const uint32_t k=uint32_t(clock)*503u+id*83u+j*17u;
        const float angle=j*2.39996f+Noise(k)*.56f;
        const float h=(Noise(k+1)-.5f)*1.32f;
        const V3 radial=Normalize(V3{std::cos(angle),h,std::sin(angle)});
        const V3 right=Normalize(Cross(up,radial));
        const float tilt=(j%2 ? 1.f : -1.f)*(.27f+Noise(k+2)*.97f);
        const V3 axis=right*std::cos(tilt)+Cross(radial,right)*std::sin(tilt);
        const V3 side=Cross(axis,radial);
        const float power=std::min(1.f,(1-t)*2.4f);
        const float half=1.12f+Noise(k+3)*.97f;
        const float head=std::min(1.f,(t+.06f)*3.8f);
        const float tail=std::max(0.f,(t-.34f)*1.48f);
        const V3 p=body+radial*.84f;
        const V3 a=p+axis*((2*tail-1)*half),b=p+axis*((2*head-1)*half);
        emit(Stroke{a,b,side*(.084f+.081f*power),power,power,Layer::Cleave});
        if(j%3==0)
            emit(Stroke{a+side*.178f,b+side*.108f,side*.067f,power,power*.89f,Layer::Cleave});
        if(t<.37f) {
            emit(Stroke{b-side*.21f,b+side*.21f,axis*.09f,1,1-t*2.6f,Layer::Spark});
            emit(Stroke{b-radial*.17f,b+radial*.17f,side*.11f,1,1-t*2.6f,Layer::Spark});
        }
    }
}

} // namespace tee::cuts
