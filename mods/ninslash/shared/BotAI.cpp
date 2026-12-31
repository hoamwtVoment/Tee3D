#include "Simulation.h"

namespace ninslash {
namespace {
V3 Top(const Terrain &b)
{
    return {(b.low.x+b.high.x)*.5f,b.high.y,(b.low.z+b.high.z)*.5f};
}

// Search adjacent walkable surfaces from the destination back to the bot.
// The base slab is excluded so it cannot shortcut every raised platform.
V3 Waypoint(const Arena &arena,V3 from,V3 goal)
{
    const auto &boxes=arena.solids;
    if(boxes.size()<2 || goal.y<.1f) return goal;
    auto nearest=[&](V3 p) {
        float best=1e8f;
        int index=0;
        for(int i=1;i<int(boxes.size());++i) {
            const auto &b=boxes[i];
            V3 d=p-V3{std::clamp(p.x,b.low.x,b.high.x),b.high.y,std::clamp(p.z,b.low.z,b.high.z)};
            const float cost=LenSq(d)+.002f*LenSq(p-Top(b));
            if(cost<best) { best=cost; index=i; }
        }
        return index;
    };
    const int start=nearest(from),end=nearest(goal);
    if(start==end) return goal;
    if(from.y+.5f<boxes[start].high.y && arena.Grounded(from)) return Top(boxes[start]);
    std::vector<int> next(boxes.size(),-1),queue{end};
    next[end]=end;
    for(size_t k=0;k<queue.size();++k) {
        const int i=queue[k];
        const auto &a=boxes[i];
        for(int j=1;j<int(boxes.size());++j) {
            if(next[j]!=-1) continue;
            const auto &b=boxes[j];
            const float x=std::max(a.low.x,b.low.x)-std::min(a.high.x,b.high.x);
            const float z=std::max(a.low.z,b.low.z)-std::min(a.high.z,b.high.z);
            if(x>2 || z>2 || a.high.y-b.high.y>6 || b.high.y-a.high.y>12) continue;
            next[j]=i;
            if(j==start) return Top(a);
            queue.push_back(j);
        }
    }
    return goal;
}
}

void Simulation::ThinkBots(float dt)
{
    for(int i=0;i<int(bots.size());++i) {
        auto &b=bots[i];
        if(b.peerId || !b.alive || b.spectator) continue;
        b.attackAge+=dt;
        b.fireDelay-=dt;
        b.jumpDelay-=dt;
        b.thinkDelay-=dt;
        if(respawn || spectator) {
            b.steering={};
            b.fireDelay=1.f;
            continue;
        }
        if(b.thinkDelay>0) continue;
        b.thinkDelay=.1f;
        const V3 delta=player-b.pos,origin=b.pos+BodyOffset;
        const float range=Len(delta);
        float limit=range;
        V3 normal{};
        const bool visible=!arena.Cast(origin,Normalize(delta),limit,normal);
        const float phase=time*1.9f+2.3f*i;
        const bool attack=visible && range<15+aiLevel*4;
        const V3 goal=attack ? player : Waypoint(arena,b.pos,player);
        const V3 offset=goal-b.pos;
        const V3 forward=Normalize({offset.x,0,offset.z});
        const V3 side{-forward.z,0,forward.x};
        V3 move=forward;
        if(attack && range<12)
            move=forward*std::clamp((range-7)*.28f,-1.f,1.f)+side*(.75f*std::sin(phase));
        const bool onGround=b.velocity.y<=0 && arena.Grounded(b.pos);
        const V3 probe=b.pos+Normalize(move)*1.8f;
        bool jump=false;
        for(const auto &d:arena.devices) {
            if(d.kind==Device::Belt || std::abs(d.at.y-b.pos.y)>.3f) continue;
            if(std::abs(probe.x-d.at.x)<1.8f && std::abs(probe.z-d.at.z)<d.halfLength+.5f) jump=true;
        }
        float ahead=2.3f;
        if(arena.Cast(origin,Normalize(move),ahead,normal,.35f)) jump=true;
        if(onGround && b.jumpDelay<=0 && (jump || (offset.y>1 && Len(offset)<9))) {
            b.velocity.y=rules.jump*tuning::SpeedUnit;
            b.jumpDelay=.75f;
        } else if(attack && onGround && arena.SurfaceBelow(probe)<b.pos.y-3) move=-move;
        b.steering=Normalize(move)*(5.f+aiLevel*1.5f);
        const V3 face=attack ? delta : offset;
        b.yaw=std::atan2(face.x,-face.z);
        b.pitch=std::atan2(face.y,std::hypot(face.x,face.z));
        b.weapon=Gun;
        if(!attack || b.fireDelay>0 || time<1.5f+i*.31f) continue;
        const float speed=22.f+aiLevel*5;
        const float spread=(4-aiLevel)*.036f*range;
        const V3 aim=delta+velocity*(range/speed*.15f*aiLevel)+side*(spread*std::sin(phase*2.3f));
        shots.push_back({origin,Normalize(aim)*speed,0,1.1f,-1-i,Gun});
        Sound(Cue::Pop,origin,.64f);
        b.attackAge=0;
        b.fireDelay=2.5f-.52f*aiLevel+.12f*i;
    }
}
} // namespace ninslash
