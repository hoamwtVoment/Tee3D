#include "Renderer.h"
#include "Simulation.h"
#include "Emotes.h"
#include "Localization.h"

namespace tee {
namespace {

constexpr std::string_view Names[EmoteWheel::Count]={
    "爱心","大笑","注意","生气","惊讶","音乐","围观","疑问",
    "困了","哎呀","吓你","眨眼","赞","冒汗","晕了","难过"
};
constexpr float Sector=2*PI/EmoteWheel::Count;
constexpr float Duration=2.15f;

void Icon(Renderer &r,int index,float x,float y,float d,float alpha=1)
{
    const float u=(index%4)*.25f,v=(index/4)*.25f;
    const float tint[]={1,1,1,alpha};
    r.SpriteUI(r.emoteAtlas,x-d*.5f,y-d*.5f,d,d,u,v,u+.25f,v+.25f,tint);
}

void DotAt(Renderer &r,float x,float y,float radius,const float *rgba)
{
    r.RoundRect(x-radius,y-radius,radius*2,radius*2,radius,rgba);
}

} // namespace

void EmoteWheel::Cancel()
{
    // The pointer belongs to the wheel, not the current Shift press.
    open=false;
    selection=-1;
}

int EmoteWheel::Update(InputFrame &in, float dt)
{
    remaining=std::max(0.f,remaining-dt);
    if(!remaining) active=-1;
    const bool hold=in.keysDown[VK_SHIFT] || in.keysDown[VK_LSHIFT] || in.keysDown[VK_RSHIFT];
    if(!hold && !open) return -1;
    // Keep relative input captured. No OS cursor warps, and no camera
    // movement on the release frame, even with several WM_INPUT packets.
    dx+=float(in.mouseDx);
    dy+=float(in.mouseDy);
    const float distance=std::hypot(dx,dy);
    if(distance>145.f) {
        dx*=145.f/distance;
        dy*=145.f/distance;
    }
    const float angle=std::atan2(dx,-dy);
    selection=distance<29 ? -1 : (int(std::round(angle/Sector))+Count)%Count;
    in.mouseDx=in.mouseDy=in.wheel=0;
    in.mouseDown[0]=in.mousePressed[0]=false;
    in.mouseDown[1]=in.mousePressed[1]=false;
    in.mousePressed[2]=false;
    if(hold) {
        open=true;
        return -1;
    }
    const int sent=selection;
    if(sent>=0) {
        active=sent;
        remaining=Duration;
    }
    Cancel();
    return sent;
}

void EmoteWheel::Draw(Renderer &r,const Simulation &game) const
{
    const float x=r.width*.5f,y=r.height*.5f;
    const float s=std::clamp(std::min(r.width,r.height)/760.f,.2f,1.65f);
    if(!open) {
        for(const auto &b:game.bots) {
            if(!b.alive || b.emote<0 || b.emote>=Count) continue;
            const V3 to=b.pos+V3{0,2.65f,0}-r.eye;
            const float depth=Dot(to,r.cameraForward);
            if(depth<.2f) continue;
            float length=Len(to);
            V3 normal{};
            if(game.arena.Cast(r.eye,Normalize(to),length,normal)) continue;
            const float scale=y*r.proj.m[1][1]/depth;
            Icon(r,b.emote,x+Dot(to,r.cameraRight)*scale,y-Dot(to,r.cameraUp)*scale,
                 std::clamp(scale,30*s,72*s));
        }
        if(active<0 || game.respawn>0) return;
        const float age=Duration-remaining;
        const float t=std::clamp(age/.14f,0.f,1.f);
        const float fade=std::min(1.f,remaining/.23f);
        const float size=s*(.54f+.46f*t+.16f*std::sin(PI*t))*fade;
        const V3 center=game.player+Simulation::BodyOffset-r.eye;
        const float depth=std::max(.2f,Dot(center,r.cameraForward));
        const float pixels=r.height*.5f*r.proj.m[1][1]/depth;
        // Offset the bubble to the left of the reticle. In first person
        // show the sender a small acknowledgement below the health HUD.
        const float bx=game.firstPerson ? 63*s : x-std::max(72*s,pixels*.85f);
        const float by=game.firstPerson ? 161*s : std::clamp(y-(Dot(center,r.cameraUp)+1.04f)*pixels-
            (33+6*std::sin(age*5))*s,55*s,r.height-60*s);
        const float outline[]={.065f,.094f,.16f,.94f*fade};
        const float fill[]={1,1,1,.98f*fade};
        DotAt(r,bx+23*size,by+36*size,9*size,outline);
        DotAt(r,bx+23*size,by+36*size,6*size,fill);
        DotAt(r,bx,by,38*size,outline);
        DotAt(r,bx,by,35*size,fill);
        Icon(r,active,bx,by,72*size,fade);
        return;
    }

    constexpr float rim[]={.12f,.21f,.32f,.44f};
    constexpr float panel[]={.045f,.09f,.165f,.82f};
    constexpr float inside[]={.085f,.16f,.25f,.65f};
    constexpr float gold[]={1,.81f,.34f,1};
    constexpr float white[]={1,1,1,1};
    constexpr float soft[]={.74f,.85f,.96f,1};
    DotAt(r,x,y+5*s,242*s,rim);
    DotAt(r,x,y,240*s,panel);
    DotAt(r,x,y,137*s,inside);
    auto title=[&](std::string_view text,float off,float font,const float *color) {
        text=i18n::Tr(text);
        const float size=font*s*std::min(1.f,210*s/std::max(1.f,r.MeasureText(text,font*s)));
        r.Label(x-r.MeasureText(text,size)*.5f,y+off*s,size,text,color);
    };
    for(int i=0;i<Count;++i) {
        const bool selected=i==selection;
        const float a=i*Sector;
        const float dist=(selected?191.f:186.f)*s;
        const float cx=x+std::sin(a)*dist,cy=y-std::cos(a)*dist;
        if(selected) {
            DotAt(r,cx,cy+3*s,41*s,rim);
            DotAt(r,cx,cy,40*s,gold);
            DotAt(r,cx,cy,36*s,white);
        }
        Icon(r,i,cx,cy,(selected ? 78 : 63)*s);
    }
    if(selection>=0) {
        Icon(r,selection,x,y-31*s,112*s);
        title(Names[selection],24,31,white);
        title("松开 Shift 发送",60,21,soft);
    } else {
        title("表情",-59,31,white);
        title("移动鼠标选择",30,21,soft);
        title("回到中心取消",54,21,soft);
    }
    const float mx=x+dx*s,my=y+dy*s;
    DotAt(r,mx,my,8*s,panel);
    DotAt(r,mx,my,5.5f*s,selection<0 ? white : gold);
}

} // namespace tee
