#include "Simulation.h"

namespace tee {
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

// Work in the shrine's frame. Adjacent tiers overlap after expansion by the
// Tee hull, so exiting one box alone could push a Tee into the next one.
void ResolveShrine(const ShrineBody &body,V3 &feet,V3 &velocity,const Arena &arena)
{
    const auto &pose=body.pose;
    const V3 p=pose.Local(feet-pose.base);
    if(std::abs(p.x)>10 || std::abs(p.z)>7 || p.y>11.06f) return;
    auto inside=[&](V3 at)->const Terrain * {
        for(const auto &box:body.Parts()) {
            if(at.y<box.high.y-eps && at.y+height>box.low.y+eps &&
               OnFootprint(box,at,radius-eps)) return &box;
        }
        return nullptr;
    };
    const Terrain *first=inside(p);
    if(!first) return;
    const float floor=arena.SurfaceBelow(feet);
    float best=1.e9f;
    V3 normal{};
    for(V3 dir:{V3{0,1,0},V3{0,-1,0},V3{1,0,0},V3{-1,0,0},V3{0,0,1},V3{0,0,-1}}) {
        const Terrain *box=first;
        for(size_t i=0;box && i<body.count;++i) {
            const V3 limit=dir.x+dir.y+dir.z>0 ? box->high+V3{radius,0,radius} :
                                                  box->low-V3{radius,height,radius};
            const float depth=Dot(limit-p,dir);
            if(depth>=best || feet.y+dir.y*depth<floor-eps) break;
            box=inside(p+dir*depth);
            if(!box) {
                best=depth;
                normal=pose.World(dir);
            }
        }
    }
    feet+=normal*best;
    velocity+=normal*std::max(0.f,-Dot(velocity,normal));
}
}

bool Arena::Cast(V3 origin,V3 direction,float &distance,V3 &normal,float margin) const
{
    bool hit=false;
    if(id==ArenaId::Baseplate && direction.y<-.0001f) {
        const float t=(margin-origin.y)/direction.y;
        const V3 at=origin+direction*t;
        if(t>=0 && t<=distance && std::abs(at.x)<=Simulation::PlateHalfSize &&
           std::abs(at.z)<=Simulation::PlateHalfSize && !Socket({at.x,0,at.z},margin)) {
            distance=t;
            normal={0,1,0};
            hit=true;
        }
    }
    for(const auto &box:solids) {
        float t=distance;
        V3 n{};
        if(!Intersect(box,origin,direction,t,n,margin)) continue;
        const V3 at=origin+direction*t;
        if(n.y && Socket({at.x,box.high.y,at.z},margin)) continue;
        hit=true;
        distance=t;
        normal=n;
    }
    for(const auto &s:shards)
        if(s.Cast(origin,direction,distance,normal,margin)) hit=true;
    for(const auto &body:shrines) {
        const auto &pose=body.pose;
        const V3 p=pose.Local(origin-pose.base),d=pose.Local(direction);
        V3 n{};
        for(const auto &part:body.Parts()) {
            if(!Intersect(part,p,d,distance,n,margin)) continue;
            hit=true;
            normal=pose.World(n);
        }
    }
    return hit;
}

bool Arena::OnShrine(V3 point) const
{
    for(const auto &body:shrines) {
        const V3 p=body.pose.Local(point-body.pose.base);
        for(const auto &box:body.Parts())
            if(p.y>=box.low.y-eps && p.y<=box.high.y+eps && OnFootprint(box,p,eps)) return true;
    }
    return false;
}

float Arena::SurfaceBelow(V3 feet) const
{
    const auto *pit=Socket({feet.x,0,feet.z});
    float y=pit ? -pit->depth : 0.f;
    for(const auto &box:solids)
        if(box.high.y>y && box.high.y<=feet.y+.01f && OnFootprint(box,feet,.001f) &&
           !Socket({feet.x,box.high.y,feet.z}))
            y=box.high.y;
    for(const auto &s:shards) {
        const float top=s.home.y+s.Offset();
        if(top>y && top<=feet.y+.01f && s.Edge(feet)<=0) y=top;
    }
    for(const auto &body:shrines) {
        const V3 p=body.pose.Local(feet-body.pose.base);
        for(const auto &box:body.Parts())
            if(box.high.y<=p.y+.01f && OnFootprint(box,p,.001f))
                y=std::max(y,body.pose.base.y+box.high.y);
    }
    return y;
}

bool Arena::Grounded(V3 feet) const
{
    if(feet.y<=eps) {
        const auto *pit=Socket({feet.x,0,feet.z},radius-eps);
        if(!pit || feet.y<=-pit->depth+eps) return true;
    }
    for(const auto &box:solids)
        if(std::abs(feet.y-box.high.y)<=eps && OnFootprint(box,feet,radius-eps) &&
           !Socket(feet,radius-eps))
            return true;
    for(const auto &s:shards)
        if(std::abs(feet.y-s.home.y-s.Offset())<=eps && s.Edge(feet)<radius-eps) return true;
    for(const auto &body:shrines) {
        const V3 p=body.pose.Local(feet-body.pose.base);
        for(const auto &box:body.Parts())
            if(std::abs(p.y-box.high.y)<=eps && OnFootprint(box,p,radius-eps)) return true;
    }
    return false;
}

void Arena::Constrain(V3 &feet,V3 &velocity) const
{
    ClampEdge(feet.x,velocity.x,halfWidth);
    ClampEdge(feet.z,velocity.z,halfDepth);
    auto inSocket=[&](float top) {
        for(const auto &s:shards) {
            if(s.home.y!=top || std::abs(feet.x-s.home.x)>MapShard::Bound ||
               std::abs(feet.z-s.home.z)>MapShard::Bound) continue;
            const float overlap=s.Edge(feet)+radius;
            if(overlap<=eps) return true;
            // Slide along an interior cut face instead of teleporting to
            // the grass above it. At a corner two planes may be in contact.
            if(overlap>=std::min(.45f,top-feet.y)) continue;
            for(int pass=0;pass<3;++pass) for(int i=0;i<s.edges;++i) {
                V3 n=s.normal[i];
                const float push=Dot(feet-s.home-s.rim[i],n)+radius;
                if(push<=0) continue;
                feet+=-n*push;
                velocity+=-n*std::max(0.f,Dot(velocity,n));
            }
            return true;
        }
        return false;
    };
    float floor=0;
    if(feet.y<=0 && inSocket(0)) {
        if(const auto *pit=Socket({feet.x,0,feet.z})) floor=-pit->depth;
    }
    if(feet.y<=floor) {
        feet.y=floor;
        velocity.y=std::max(velocity.y,0.f);
    }
    // Physics substeps are 5 ms or shorter. Expand by the character hull
    // and project the feet onto the nearest face, keeping tangential speed.
    for(const auto &box:solids) {
        if(feet.y>=box.high.y || feet.y+height<=box.low.y ||
           !OnFootprint(box,feet,radius) || inSocket(box.high.y)) continue;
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
    for(const auto &s:shards) {
        const float top=s.home.y+s.Offset(),bottom=top-s.depth-height;
        if(feet.y>=top || feet.y<=bottom || std::abs(feet.x-s.home.x)>MapShard::Bound+radius ||
           std::abs(feet.z-s.home.z)>MapShard::Bound+radius) continue;
        V3 n{};
        const float side=radius-s.Edge(feet,&n);
        if(side<=0) continue;
        const float above=top-feet.y,below=feet.y-bottom;
        if(above<=side && above<=below) {
            feet.y=top;
            velocity.y=std::max(0.f,velocity.y);
        } else if(below<=side && bottom>=floor) {
            feet.y=bottom;
            velocity.y=std::min(0.f,velocity.y);
        } else {
            feet+=n*side;
            velocity+=n*std::max(0.f,-Dot(velocity,n));
        }
    }
    for(const auto &body:shrines) {
        const V3 delta=feet-body.pose.base;
        if(delta.x*delta.x+delta.z*delta.z>12*12) continue;
        ResolveShrine(body,feet,velocity,*this);
        ClampEdge(feet.x,velocity.x,halfWidth);
        ClampEdge(feet.z,velocity.z,halfDepth);
    }
}

} // namespace tee
