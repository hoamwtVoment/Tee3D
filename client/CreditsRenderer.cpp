#include "Credits.h"
#include "CreditModels.h"
#include "Art.h"
#include "Visibility.h"

namespace tee {
namespace {

constexpr float panel[]={.045f,.087f,.16f,.91f};
constexpr float gold[]={1,.81f,.34f,1};
constexpr float white[]={1,1,1,1};
constexpr float mint[]={.54f,1,.83f,1};

void Sign(Renderer &r,const Exhibit &ex,bool nearby,float scale)
{
    const V3 delta=ex.position+art::Up*3.28f-r.eye;
    const float depth=Dot(delta,r.cameraForward);
    if(depth<1) return;
    const float pixels=r.height*.5f*r.proj.m[1][1]/depth;
    const float x=r.width*.5f+Dot(delta,r.cameraRight)*pixels;
    const float y=r.height*.5f-Dot(delta,r.cameraUp)*pixels;
    const float font=(nearby ? 24.f : 19.f)*scale;
    const float width=r.MeasureText(ex.name,font);
    if(y<78*scale || y>r.height-90*scale || x<width*.5f || x>r.width-width*.5f) return;
    r.RoundRect(x-width*.5f-11*scale,y-font*.5f-6*scale,width+22*scale,font+12*scale,9*scale,panel);
    r.Label(x-width*.5f,y-font*.5f,font,ex.name,nearby ? gold : white);
}

void Card(Renderer &r,const Exhibit *ex,float scale)
{
    const float x=r.width*.5f;
    auto label=[&](float y,float size,std::string_view text,const float *color) {
        const float w=r.MeasureText(text,size*scale);
        r.Label(x-w*.5f,y,size*scale,text,color);
    };
    r.RoundRect(20*scale,20*scale,256*scale,47*scale,13*scale,panel);
    r.Label(36*scale,30*scale,24*scale,"贡献浮岛",gold);
    r.Label(158*scale,33*scale,18*scale,"Esc  返回",white);
    if(!ex) {
        r.RoundRect(x-243*scale,r.height-74*scale,486*scale,50*scale,15*scale,panel);
        label(r.height-61*scale,21,"WASD 移动    ·    走近查看贡献    ·    F5 切换视角",white);
        return;
    }
    const bool more=*ex->detail;
    const float h=more ? 145.f : 113.f;
    const float top=r.height-(h+22)*scale;
    const float w=std::max({510.f,r.MeasureText(ex->detail,19)+58,r.MeasureText(ex->work,21)+58});
    r.RoundRect(x-w*.5f*scale,top,w*scale,h*scale,17*scale,panel);
    label(top+13*scale,25,std::string(ex->name)+"    /    "+ex->role,mint);
    label(top+57*scale,21,ex->work,white);
    if(more) label(top+91*scale,19,ex->detail,white);
}

} // namespace

void Credits::Draw(Renderer &r)
{
    using namespace art;
    r.View(scene.camEye,scene.camTarget,scene.CameraUp());
    r.Begin(scene.time);
    r.DrawBackdrop(false);
    DrawGalleryIsland(r,scene.arena,landscape);
    DrawShadows(r,scene);
    const Visibility view(r);
    const auto *nearby=Nearby();
    const float scale=std::min(r.width/1000.f,r.height/800.f);
    for(const auto &ex:exhibits) {
        const V3 p=ex.position;
        if(!view.Contains(p+Up*1.5f,2.3f)) continue;
        V3 offset=scene.player-p;
        offset.y=0;
        const V3 to=p+Up*1.5f-r.eye;
        // The third-person camera can orbit behind a stand. Never fill
        // the frame with the inside of a model or obscure the visitor.
        const V3 arm=scene.player+Simulation::BodyOffset-r.eye;
        const float u=std::clamp(Dot(arm,to)/std::max(.001f,LenSq(arm)),0.f,1.f);
        if(Len(to-arm*u)<1.15f) continue;
        const bool active=nearby==&ex;
        const auto accent=Color::Hex(active ? 0xffc245 : 0x67dec8);
        r.Shadow(p,1.9f,1.9f,.46f);
        Rod(r,p,p+Up*.49f,2.86f,Color::Hex(0x2b4059),.028f);
        Rod(r,p+Up*.29f,p+Up*.39f,2.91f,accent,0,Paint::Flat);
        Rod(r,p+Up*.48f,p+Up*.58f,2.78f,Color::Hex(0xffedbc),.012f);
        r.Shadow(p+Up*.59f,1.08f,.81f,.47f);
        DrawCreditModel(r,ex.skin,p+Up*.59f,Normalize(offset),scene.time+p.x*.16f+2,markings);
        Sign(r,ex,active,scale);
    }
    Actor visitor{};
    visitor.at=scene.player;
    visitor.velocity=scene.velocity;
    visitor.phase=scene.stride;
    visitor.heading=scene.yaw;
    visitor.look=scene.WorldAim();
    visitor.airborne=!scene.grounded;
    visitor.clock=scene.time;
    visitor.hooking=scene.hook.Visible();
    visitor.hookPoint=scene.hook.point;
    visitor.firstPerson=scene.firstPerson;
    if(!visitor.firstPerson && scene.bodyOpacity>.01f) {
        r.ActorOpacity(scene.bodyOpacity);
        DrawActor(r,visitor);
        r.ActorOpacity(1);
    }
    DrawHook(r,visitor);
    Card(r,nearby,scale);
    r.FlushUI();
}

} // namespace tee
