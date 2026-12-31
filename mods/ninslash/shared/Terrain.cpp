#include "Simulation.h"

namespace ninslash {
namespace {
constexpr float radius=Simulation::BodyRadius;
constexpr float height=Simulation::BodyOffset.y+radius;
constexpr float eps=.0001f;

bool OnFootprint(const Terrain &box,V3 pos,float padding)
{
    return pos.x>box.low.x-padding && pos.x<box.high.x+padding &&
           pos.z>box.low.z-padding && pos.z<box.high.z+padding;
}

// Slab test on a normalized ray. Discard exits so a ray leaving the point
// of a previous impact can bounce without hitting the same face at t=0.
bool Intersect(const Terrain &box,V3 p,V3 d,float &limit,V3 &normal,float margin)
{
    float enter=-1e9f,exit=1e9f;
    V3 n{};
    auto axis=[&](float o,float dir,float lo,float hi,V3 unit) {
        lo-=margin;
        hi+=margin;
        if(std::abs(dir)<.000001f) return o>=lo && o<=hi;
        const float a=((dir>0 ? lo : hi)-o)/dir;
        const float b=((dir>0 ? hi : lo)-o)/dir;
        if(a>enter) {
            enter=a;
            n=dir>0 ? -unit : unit;
        }
        exit=std::min(exit,b);
        return enter<=exit;
    };
    if(!axis(p.x,d.x,box.low.x,box.high.x,{1,0,0}) ||
       !axis(p.y,d.y,box.low.y,box.high.y,{0,1,0}) ||
       !axis(p.z,d.z,box.low.z,box.high.z,{0,0,1}) ||
       exit<=eps || enter>limit || enter < -eps) return false;
    limit=std::max(0.f,enter);
    normal=n;
    return true;
}

void ClampEdge(float &position,float &velocity,float extent)
{
    if(std::abs(position)<=extent) return;
    position=std::clamp(position,-extent,extent);
    if(position*velocity>0) velocity=0;
}
}

bool Arena::Cast(V3 origin,V3 direction,float &distance,V3 &normal,float margin) const
{
    if(id==ArenaId::Baseplate) {
        if(direction.y>=-.0001f) return false;
        const float t=(margin-origin.y)/direction.y;
        const V3 hit=origin+direction*t;
        if(t<0 || t>distance || std::abs(hit.x)>Simulation::PlateHalfSize ||
           std::abs(hit.z)>Simulation::PlateHalfSize) return false;
        distance=t;
        normal={0,1,0};
        return true;
    }
    bool hit=false;
    for(const auto &box:solids)
        if(Intersect(box,origin,direction,distance,normal,margin)) hit=true;
    return hit;
}

float Arena::SurfaceBelow(V3 feet) const
{
    float y=0;
    for(const auto &box:solids)
        if(box.high.y>y && box.high.y<=feet.y+.01f && OnFootprint(box,feet,.001f))
            y=box.high.y;
    return y;
}

bool Arena::Grounded(V3 feet) const
{
    if(feet.y<=eps) return true;
    for(const auto &box:solids)
        if(std::abs(feet.y-box.high.y)<=eps && OnFootprint(box,feet,radius-eps))
            return true;
    return false;
}

void Arena::Constrain(V3 &feet,V3 &velocity) const
{
    ClampEdge(feet.x,velocity.x,halfWidth);
    ClampEdge(feet.z,velocity.z,halfDepth);
    if(feet.y<=0) {
        feet.y=0;
        velocity.y=std::max(velocity.y,0.f);
    }
    // Physics substeps are 5 ms or shorter. Expand by the character hull
    // and project the feet onto the nearest face, keeping tangential speed.
    for(const auto &box:solids) {
        if(feet.y>=box.high.y || feet.y+height<=box.low.y ||
           !OnFootprint(box,feet,radius)) continue;
        const V3 lo=box.low-V3{radius,height,radius};
        const V3 hi=box.high+V3{radius,0,radius};
        const V3 a=feet-lo,b=hi-feet;
        float amount=std::min({a.x,b.x,a.y,b.y,a.z,b.z});
        if(amount==b.y) { feet.y=hi.y; velocity.y=std::max(velocity.y,0.f); }
        else if(amount==a.y) { feet.y=lo.y; velocity.y=std::min(velocity.y,0.f); }
        else if(amount==a.x) { feet.x=lo.x; velocity.x=std::min(velocity.x,0.f); }
        else if(amount==b.x) { feet.x=hi.x; velocity.x=std::max(velocity.x,0.f); }
        else if(amount==a.z) { feet.z=lo.z; velocity.z=std::min(velocity.z,0.f); }
        else { feet.z=hi.z; velocity.z=std::max(velocity.z,0.f); }
    }
}

} // namespace ninslash
