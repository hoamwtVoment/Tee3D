#include "Game.h"
#include "Localization.h"

namespace tee {
void App::WatchInput()
{
    const auto &f=inputFrame;
    if(f.mousePressed[1]) {
        if(following>=0 && following<int(bots.size())) {
            spectatorEye=camEye;
            yaw=bots[following].yaw;
            pitch=bots[following].pitch;
        }
        following=-1;
        return;
    }
    if(f.mousePressed[0] && following<0) {
        // Prefer the nearest visible body under the free-camera reticle.
        float limit=160;
        const auto ray=Forward();
        V3 normal{};
        arena.Cast(spectatorEye,ray,limit,normal);
        for(size_t i=0;i<bots.size();++i) {
            const auto &b=bots[i];
            if(!b.alive || b.spectator || b.kicked) continue;
            const auto to=b.pos+BodyOffset-spectatorEye;
            const auto depth=Dot(to,ray);
            if(depth<=0 || depth>=limit || LenSq(to-ray*depth)>BodyRadius*BodyRadius) continue;
            limit=depth;
            following=int(i);
        }
        if(following<0) SetMessage(i18n::Text("请瞄准玩家，或按方向键切换"));
        return;
    }
    const bool back=f.keysPressed[VK_LEFT];
    if((back || f.keysPressed[VK_RIGHT] || f.mousePressed[0]) && !bots.empty()) {
        const int count=int(bots.size());
        int next=following<0 ? (back?0:-1) : following;
        for(int i=0;i<count;++i) {
            next=(next+(back?-1:1)+count)%count;
            if(bots[next].alive && !bots[next].spectator && !bots[next].kicked) { following=next; break; }
        }
    }
    if(following<0) return;
    if(f.keysPressed[VK_F5]) { followFirst=!followFirst; followOrbit=0; }
    if(f.keysPressed[VK_F6] || f.keysPressed[VK_F7]) {
        const int next=f.keysPressed[VK_F6] ? 2 : 3;
        followFirst=false;
        followOrbit=followOrbit==next ? 0 : next;
    }
    if(!followFirst && f.wheel)
        cameraDistance=std::clamp(cameraDistance-.65f*f.wheel/WHEEL_DELTA,4.65f,11.f);
    const bool board=f.keysDown[VK_TAB];
    inputFrame={};
    inputFrame.keysDown[VK_TAB]=board;
}

bool App::FollowCamera()
{
    if(!spectator || following<0 || following>=int(bots.size()) ||
       bots[following].kicked || bots[following].spectator ||
       (!bots[following].alive && bots[following].respawn<=0)) {
        following=-1;
        return false;
    }
    // Use the target's look and collision-aware camera without modifying
    // their input, their body, or our free spectator's saved position.
    const auto &b=bots[following];
    Simulation view;
    view.player=b.pos;
    view.yaw=b.yaw;
    view.pitch=b.pitch;
    view.cameraDistance=cameraDistance;
    view.firstPerson=followFirst && b.alive;
    view.shoulderView=followOrbit==2;
    view.frontView=followOrbit==3;
    view.arena=arena;
    view.bots=bots;
    view.bots[following].alive=false;
    view.SyncCamera();
    camEye=view.camEye;
    camTarget=view.camTarget;
    bodyOpacity=view.bodyOpacity;
    aimDir=view.aimDir;
    r.View(camEye,camTarget,view.CameraUp());
    return true;
}
} // namespace tee
