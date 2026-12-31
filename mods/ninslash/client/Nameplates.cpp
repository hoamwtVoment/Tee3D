#include "Game.h"

namespace ninslash {

void App::DrawNameplates()
{
    const float scale=std::clamp(std::min(r.width,r.height)/850.f,.65f,1.55f);
    const float cx=r.width*.5f,cy=r.height*.5f;
    const float focal=cy*r.proj.m[1][1];
    auto label=[&](V3 feet,const std::string &name,bool self,bool emote,int speaker,bool typing,float opacity) {
        if(opacity<.1f) return;
        const V3 to=feet+BodyOffset-r.eye;
        const float depth=Dot(to,r.cameraForward);
        if(depth<=BodyRadius+.15f || depth>75) return;
        float distance=Len(to);
        V3 normal{};
        if(!self && arena.Cast(r.eye,Normalize(to),distance,normal)) return;
        const float pixels=focal/depth;
        const float x=cx+Dot(to,r.cameraRight)*pixels;
        const float y=cy-Dot(to,r.cameraUp)*pixels;
        const float size=std::clamp(16+pixels*.075f/scale,17.f,24.f)*scale;
        const float w=r.MeasureText(name,size);
        const float bottom=y-pixels*(BodyRadius+.08f)-5*scale;
        float top=bottom-(name.empty() ? 0 : size);
        if(emote) {
            const float iconY=cy-Dot(to+V3{0,2.65f-BodyOffset.y,0},r.cameraUp)*pixels;
            top=std::min(top,iconY-std::clamp(pixels,30*scale,72*scale)*.58f-size);
        }
        if(x<0 || x>r.width || top<0 || top>r.height-size) return;
        // Keep the aiming point clear, especially when the camera dives into the body.
        if(std::abs(x-cx)<w*.5f+18*scale && std::abs(top+size*.5f-cy)<30*scale)
            top=cy-24*scale-size;
        if(!self && !spectator && !firstPerson && bodyOpacity>.5f) {
            const V3 here=player+BodyOffset-r.eye;
            const float dz=Dot(here,r.cameraForward);
            if(dz>BodyRadius && depth>dz) {
                const float sx=cx+Dot(here,r.cameraRight)*focal/dz;
                const float sy=cy-Dot(here,r.cameraUp)*focal/dz;
                const float radius=BodyRadius*focal/dz;
                if(std::abs(sx-x)<radius+w*.5f && std::abs(sy-top-size*.5f)<radius+size*.5f) return;
            }
        }
        const float alpha=std::clamp((75-depth)/22.f,0.f,1.f)*opacity;
        const float color[]={1,self ? .87f : 1.f,self ? .57f : 1.f,alpha};
        r.Label(std::round(x-w*.5f),std::round(top),size,name,color,1.9f*scale);
        if(speaker>=0 && distance<58.f) {
            const float fade=std::clamp((58.f-distance)/16.f,0.f,1.f);
            chat.DrawBubble(r,speaker,typing,x,top,std::min(21*scale,size+scale),alpha*fade,time);
        }
    };
    for(size_t i=0;i<bots.size();++i) {
        const auto &b=bots[i];
        if(!b.alive || b.spectator || b.kicked) continue;
        const bool watching=spectator && following==int(i);
        if(watching && (followFirst || bodyOpacity<=.2f)) continue;
        // Slot zero is for offline chat. A training bot must never inherit it.
        const auto name=watching ? std::string{} : b.peerId ? PeerName(b.peerId) : TargetName(int(i));
        label(b.pos,name,false,b.emote>=0,b.peerId ? b.peerId : -1,b.typing,PeerOpacity(b));
    }
    if(!spectator && !firstPerson && !respawn && bodyOpacity>.2f)
        label(player,profile.name,true,false,network.Id(),chat.open,bodyOpacity);
}

} // namespace ninslash
