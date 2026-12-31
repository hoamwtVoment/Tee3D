#include "Motion.h"

#include <cstdio>
#include <cstdlib>

using namespace ninslash;

namespace {

void Check(bool ok, const char *what, bool fp, float aim, int ms)
{
    if(ok) return;
    std::fprintf(stderr,"%s, %s, aim %.3f at %d ms\n",what,fp?"first":"third",aim,ms);
    std::exit(1);
}

void Track(bool fp, float aim)
{
    auto sample=[&](float t) { return motion::SampleHammer(t,aim,fp); };
    const auto start=sample(0), finish=sample(motion::SwingTime);
    const auto mirror=[](V3 p) { return V3{-p.x,p.y,p.z}; };
    Check(Len(start.Head()-mirror(finish.Head()))<.0001f,"combo seam",fp,aim,0);
    Check(Dot(start.across,mirror(finish.across))<-.999f,"face seam",fp,aim,0);

    auto previous=start;
    float worst=1;
    for(int i=1;i<=320;++i) {
        const float t=i*.001f;
        const auto pose=sample(t);
        Check(std::abs(Dot(pose.axis,pose.across))<.0001f,"rigid frame",fp,aim,i);
        Check(Dot(pose.across,previous.across)>.995f,"face discontinuity",fp,aim,i);
        Check(Dot(pose.axis,previous.axis)>.997f,"handle discontinuity",fp,aim,i);
        Check(Len(pose.palm-previous.palm)<.065f,"wrist pop",fp,aim,i);
        if(!fp) Check(Len(pose.palm)>.89f,"wrist inside body",fp,aim,i);
        // Different interval from the animator: compare the rendered head
        // positions, not a second invocation of its own orientation code.
        if(i>=(fp?95:60) && i<=(fp?154:220)) {
            const V3 direction=Normalize(sample(t+.0005f).Head()-sample(t-.0005f).Head());
            const float faceDot=Dot(direction,pose.across);
            worst=std::min(worst,faceDot);
            Check(faceDot>.998f,"leading face is not tangent",fp,aim,i);
        }
        previous=pose;
    }
    std::printf("%s, aim %.2f: worst leading alignment %.6f\n",fp?"first":"third",aim,worst);
}

} // namespace

int main()
{
    for(float aim:{-1.f,0.f,.32f,1.f}) Track(false,aim);
    Track(true,0);
}
