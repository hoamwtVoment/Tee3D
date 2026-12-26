#include "Prediction.h"
#include "Tuning.h"

namespace tee {
void Prediction::Sent(MoveSample sample)
{
    // Never extrapolate through an entire connection stall.
    if(pending.size()==MaxSamples) pending.pop_front();
    pending.push_back(sample);
}

void Prediction::Reset()
{
    pending.clear();
    offset={};
}

void Prediction::Reconcile(Simulation &game,uint32_t ack,V3 previous,float previousStride,bool reset)
{
    // The snapshot replaced the displayed pose. Any outstanding correction
    // is already represented by previous; do not add it a second time.
    offset={};
    while(!pending.empty() && pending.front().sequence<=ack) pending.pop_front();
    if(reset || game.spectator || game.respawn>0) {
        Reset();
        return;
    }
    if(!ack) return;
    auto input=std::move(game.inputFrame);
    const auto yaw=game.yaw,pitch=game.pitch,zoom=game.cameraDistance;
    const bool first=game.firstPerson,shoulder=game.shoulderView,front=game.frontView;
    for(const auto &m:pending) {
        game.yaw=m.yaw;
        game.pitch=m.pitch;
        game.firstPerson=m.first;
        game.shoulderView=m.shoulder;
        game.frontView=false;
        game.cameraDistance=m.distance;
        auto &f=game.inputFrame;
        f={};
        f.keysDown['W']=(m.buttons&1)!=0;
        f.keysDown['A']=(m.buttons&2)!=0;
        f.keysDown['S']=(m.buttons&4)!=0;
        f.keysDown['D']=(m.buttons&8)!=0;
        f.keysPressed[VK_SPACE]=(m.buttons&64)!=0;
        f.mousePressed[0]=(m.buttons&512)!=0;
        f.mouseDown[1]=(m.buttons&256)!=0;
        f.mousePressed[1]=(m.buttons&1024)!=0;
        game.PredictMovement(1.f/tuning::TickRate);
    }
    game.inputFrame=std::move(input);
    game.yaw=yaw;
    game.pitch=pitch;
    game.firstPerson=first;
    game.shoulderView=shoulder;
    game.frontView=front;
    game.cameraDistance=zoom;
    const auto delta=previous-game.player;
    if(!game.ninja.dash && LenSq(delta)<1.5f*1.5f) {
        offset=delta;
        game.stride=previousStride;
        Display(game);
    }
}

void Prediction::Advance(Simulation &game,float dt)
{
    if(game.spectator || game.respawn>0) { Reset(); return; }
    if(dt<=0) return;
    // Restore the reconciled physical position first: collisions, jump
    // eligibility and acceleration must not depend on visual smoothing.
    game.player=game.player-offset;
    game.PredictMovement(dt);
    // 35 ms half-life, independent of snapshot and display refresh rates.
    offset=game.ninja.dash ? V3{} : offset*std::exp(-20.f*dt);
    Display(game);
}

void Prediction::Display(Simulation &game)
{
    if(game.grounded) offset.y=0;
    const float distance=Len(offset);
    if(distance<.0001f) { offset={}; return; }

    // Don't ease through a corner or carry the visible feet over a ledge.
    // Check a scratch pose so a rejected correction never changes velocity.
    const V3 visible=game.player+offset;
    V3 checked=visible,velocity{},normal{};
    game.arena.Constrain(checked,velocity);
    float limit=distance;
    if(LenSq(checked-visible)>.00000001f || game.arena.Grounded(visible)!=game.grounded ||
       game.arena.Cast(game.player+Simulation::BodyOffset,offset/distance,limit,normal,
                       Simulation::BodyRadius-.001f)) {
        offset={};
        return;
    }
    game.player=visible;
}
void RemoteMotion::Push(const Simulation &game,bool reset)
{
    if(reset || (!frames.empty() && (game.time<=frames.back().time ||
       game.time-frames.back().time>.18f || game.bots.size()!=frames.back().actors.size())))
        frames.clear();
    if(frames.empty()) cursor=game.time-.03f;
    if(frames.size()==8) frames.pop_front();
    frames.push_back({game.time,game.bots});
    if(frames.size()<2) return;
    // The dash freezes ordinary velocity. Recover its direction from the two
    // authoritative positions for rendering only, even if the player turns.
    const auto &previous=frames[frames.size()-2];
    for(size_t i=0;i<game.bots.size();++i) {
        auto &now=frames.back().actors[i];
        const auto &old=previous.actors[i];
        if(now.weapon!=Ninja || now.attackAge>=Simulation::NinjaState::Dash ||
           !now.alive || !old.alive || now.peerId!=old.peerId || now.spawnFlash>old.spawnFlash) continue;
        now.velocity=(now.pos-old.pos)/(game.time-previous.time);
    }
}

std::vector<Bot> &RemoteMotion::SampleFrame(float dt)
{
    if(frames.empty()) { display.clear(); return display; }
    const auto &latest=frames.back();
    // Keep a little over a tick in reserve. Slew instead of jumping to
    // each arrival timestamp when packets arrive in a burst.
    const float error=latest.time-.03f-cursor;
    cursor=std::min(latest.time,cursor+dt*std::clamp(1.f+error*3.f,.90f,1.10f));
    if(latest.time-cursor>.13f) cursor=latest.time-.03f;
    while(frames.size()>2 && frames[1].time<=cursor) frames.pop_front();
    display=latest.actors;
    if(frames.size()<2) return display;
    const auto &a=frames[0],&b=frames[1];
    const float t=std::clamp((cursor-a.time)/(b.time-a.time),0.f,1.f);
    for(size_t i=0;i<display.size();++i) {
        auto &out=display[i];
        const auto &p=a.actors[i],&q=b.actors[i];
        if(!out.alive || !p.alive || !q.alive || p.peerId!=out.peerId || q.peerId!=out.peerId ||
           LenSq(p.pos-q.pos)>9 || LenSq(q.pos-out.pos)>9 || out.spawnFlash>p.spawnFlash) continue;
        out.pos=Lerp(p.pos,q.pos,t);
        out.doubleJump=t<.5f ? p.doubleJump : q.doubleJump;
        out.yaw=p.yaw+std::remainder(q.yaw-p.yaw,2*PI)*t;
        out.pitch=std::lerp(p.pitch,q.pitch,t);
        out.stride=p.stride+std::remainder(q.stride-p.stride,2*PI)*t;
        if(out.hooking && p.hooking && q.hooking) out.hookPoint=Lerp(p.hookPoint,q.hookPoint,t);
        if(out.weapon==p.weapon && out.weapon==q.weapon && p.attackAge<=q.attackAge &&
           q.attackAge<=out.attackAge) out.attackAge=std::lerp(p.attackAge,q.attackAge,t);
    }
    return display;
}
} // namespace tee
