#include "Art.h"
#include "Tuning.h"

namespace ninslash::art {

void DrawBeam(Renderer &r, const Beam &beam)
{
    const float hold=beam.reflects ? tuning::BounceTime : 0;
    const float fade=std::clamp((beam.age-hold)/tuning::BeamFade,0.f,1.f);
    const float power=std::sqrt(1-fade);
    if(power<.01f) return;
    const V3 segment=beam.b-beam.a;
    const V3 center=(beam.a+beam.b)*.5f;
    const V3 across=Normalize(Cross(segment,center-r.eye));
    const V3 x=r.cameraRight, y=r.cameraUp;
    // A physical light tube with a narrow white stripe and an outer glow.
    // Both segments fade together, so the corner remains easy to read.
    Rod(r,beam.a,beam.b,.225f*power,{},0,Paint::Laser);
    if(LenSq(across)>.5f)
        r.Mark(Decal::Ray,center,segment,across*(1.12f*power),Color::Hex(0x496cff,.62f*power));

    const float pulse=1.f-std::clamp(std::abs(beam.age-hold)*8,0.f,1.f);
    const float size=(.34f+.21f*pulse)*power;
    const V3 p=beam.b;
    const V3 front=Normalize(r.eye-p);
    r.Draw(r.puff,Pose(p,V3{size,size,size}),Color::Hex(0x3358ff),.013f,Paint::Flat);
    const V3 spark=p+front*(.46f*size);
    r.Draw(r.puff,Pose(spark,V3{size,size,size}*.62f),Color::Hex(0xdfffff),0,Paint::Flat);
    r.Mark(Decal::Halo,spark,x*(size*5),y*(size*5),Color::Hex(0x5bbdff,.78f*power));
    r.Mark(Decal::Glint,spark+front*(.32f*size),x*(size*3.9f),y*(size*4.8f),
           Color::Hex(0xeeffff,power));
    if(!beam.reflects) return;

    const float span=1.1f+3.1f*beam.age;
    r.Mark(Decal::Ring,p+Up*.024f,{span,0,0},{0,0,-span},Color::Hex(0x93f9ff,power),.053f);
    r.Mark(Decal::Halo,p+Up*.018f,{3.2f,0,0},{0,0,-3.2f},Color::Hex(0x355aff,.8f*power));
    for(int i=0;i<7;++i) {
        const float angle=i*2.4f;
        const V3 out=Normalize({std::cos(angle),.42f+.51f*(i%3),std::sin(angle)});
        const V3 end=p+out*((.58f+.125f*(i%4))*(.45f+beam.age*2.5f));
        Rod(r,end-out*(.29f*power),end,.053f*power,Color::Hex(0xb0faff),0,Paint::Flat);
    }
}

} // namespace ninslash::art
