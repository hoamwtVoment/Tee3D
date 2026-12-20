#include "Art.h"
#include "DomainCuts.h"

namespace tee::art {
namespace {

// The sustained choir starts at OST 02:02.14 / episode 15:09.746. All cues
// below are offsets on that same clock, even for a spectator joining late.
constexpr float Choir=Shrine::Open;

float Ease(float a,float b,float t)
{
    float u=std::clamp((t-a)/(b-a),0.f,1.f);
    return u*u*(3-2*u);
}

float Hash(int i)
{
    uint32_t x=uint32_t(i)*0x9e3779b9u;
    x=(x^(x>>16))*0x7feb352du;
    return float(x^(x>>15))/4294967296.f;
}

V3 Front(float yaw) { return {std::sin(yaw),0,-std::cos(yaw)}; }

void Streak(Renderer &r,V3 p,V3 axis,float length,float width,float flash)
{
    V3 normal=Normalize(Cross(r.cameraForward,axis));
    r.Mark(Decal::Slash,p,axis*length,normal*(width*3.4f),Color::Hex(0xffffff),flash);
}

void Caster(Renderer &r,V3 p,float yaw,float t)
{
    Actor actor;
    actor.at=p;
    actor.heading=yaw;
    actor.look=Front(yaw);
    actor.seal=t;
    DrawActor(r,actor);
}

void Bars(Renderer &r,float h)
{
    if(h<=0) return;
    r.Rect(0,0,float(r.width),h,0,0,0);
    r.Rect(0,r.height-h,float(r.width),h,0,0,0);
}

} // namespace

void DrawSeal(Renderer &r,const Actor &actor,V3 body,Color hands)
{
    const bool fp=actor.firstPerson;
    V3 front=fp ? r.cameraForward : Front(actor.heading);
    V3 up=fp ? r.cameraUp : Up;
    V3 right=fp ? r.cameraRight : Cross(front,Up);
    const float t=actor.seal,join=Ease(.06f,.62f,t);
    const float scale=fp ? .39f : 1.f;
    V3 p=body+front*(fp ? .73f : .89f)-up*(fp ? .193f : .27f);
    for(float s:{-1.f,1.f}) {
        V3 at=p+(right*(s*(.161f+.72f*(1-join)))+
                up*(.13f*std::sin(PI*join)-.21f*(1-join)))*scale;
        V3 axis=Normalize(up-right*(s*(.18f+.49f*join)));
        r.Draw(r.sphere,Basis(Cross(axis,front)*(.249f*scale),axis*(.466f*scale),
               front*(.334f*scale),at),hands,.034f*scale);
    }
    r.Mark(Decal::Ray,p+front*(.153f*scale)+up*(.12f*scale),up*(.40f*scale),right*(.026f*scale),
           Color::Hex(0xffedaa,join*.87f));
    r.Mark(Decal::Halo,p+front*(.21f*scale),right*(1.4f*scale),up*(1.2f*scale),
           Color::Hex(0xff6e13,.32f*join));
    r.Mark(Decal::Glint,p+(front*.23f+up*.114f)*scale,right*(.52f*scale),up*(.52f*scale),
           Color::Hex(0xffedaa,.81f*Ease(.47f,.61f,t)*(1-Ease(.61f,.73f,t))));
}

void DrawShrine(Renderer &r,const Shrine &d,bool closeUp,float retreat)
{
    float t=d.age;
    const auto pose=d.Pose();
    const V3 z=pose.z,x=pose.x;
    V3 p=closeUp ? d.origin : pose.base;
    const float sink=Ease(.04f,1.f,retreat);
    if(retreat>0) p.y=std::lerp(p.y,d.groundY-12.35f,sink);
    const float fade=1-Ease(0,.87f,retreat);
    if(t<Shrine::Emerge) {
        if(!closeUp) {
            float size=(1+4*Ease(0,Choir,t))*fade;
            if(size<=0) return;
            V3 behind=d.origin+Up*1.25f-z*.8f;
            r.Mark(Decal::Halo,behind,r.cameraRight*size,r.cameraUp*size,Color::Hex(0xeb0005));
            r.Mark(Decal::Shadow,behind+z*.01f,r.cameraRight*(size*.83f),
                   r.cameraUp*(size*.83f),Color::Hex(0x090008),.2f);
        }
        return;
    }
    if(!r.sanctuary.vertices) BuildShrine(r);
    if(!r.sanctuary.vertices || !r.maw.vertices || !r.jaw.vertices ||
       !r.ribs.vertices || !r.bones.vertices) return;
    // The insert is a tighter, faster bite than the world-space collider.
    const float open=closeUp ? Ease(3.92f,4.13f,t) : pose.open;
    const float bones=pose.bones;
    const bool silhouette=closeUp && t<2.12f;
    const bool monochrome=closeUp && t<7.60f;
    r.Domain({bones,closeUp ? -20.f : d.groundY,retreat},silhouette ? -2.f : monochrome ? -1.f : 0.f);
    if(!closeUp && p.y>d.groundY) {
        // A cast from the edge of a high landing grows its own masonry
        // footing from the valley. Never suspend the steps over empty air.
        const float h=p.y-d.groundY;
        r.Draw(r.block,Basis(x*13.4f,Up*(h+.4f),z*7.3f,p-Up*(.5f*h)),
               Color::Hex(0x241318),0,Paint::Temple);
        for(float y=1;y<std::min(h,64.f);y+=1.55f)
            r.Draw(r.block,Basis(x*13.49f,Up*.13f,z*7.41f,p-Up*y),
                   Color::Hex(0x623432),0,Paint::Temple);
    }
    auto part=[&](Mesh &mesh,float lift) {
        r.Draw(mesh,Basis(x,Up,z,p+Up*lift),{},0,Paint::Temple);
    };
    // Bring the columns in from beyond the lens rather than popping the
    // whole gate into view on one frame of the pullback.
    if(!closeUp || silhouette || t>=4.28f) part(r.sanctuary,0);
    else if(t>=4.08f) {
        float spread=1+1.42f*(1-Ease(4.08f,4.28f,t));
        r.Draw(r.sanctuary,Basis(x*spread,Up,z,p),{},0,Paint::Temple);
    }
    // The smaller fangs unfold from the arch, not from the moving posts.
    if(!closeUp || silhouette || t>=4.31f) part(r.ribs,0);
    else if(t>4.10f) {
        float unfold=Ease(4.10f,4.31f,t);
        V3 at=p+Up*(5.67f*(1-unfold));
        r.Draw(r.ribs,Basis(x*(.61f+.39f*unfold),Up*unfold,z,at),{},0,Paint::Temple);
    }
    // Both jaws part from one seam. Conceal the side teeth inside the
    // recessed arch until they rise out of the ink.
    part(r.maw,-1.71f*(1-open));
    part(r.jaw,1.71f*(1-open));
    if(bones>0) part(r.bones,-3.15f*(1-bones));
    r.Domain();
    if(monochrome) return;
    const float color=fade*Ease(Shrine::Emerge,Shrine::Jaw,t)*(1-Ease(Shrine::End-1.15f,Shrine::End,t));
    if(retreat>0 && pose.base.y+12>d.groundY) {
        // Cinders keep rising while the gate recedes. Only emit them from
        // masonry that was already above the ground when the cast stopped.
        for(int i=0;i<56;++i) {
            float u=std::clamp((retreat-Hash(i)*.32f)*1.48f,0.f,1.f);
            if(u<=0 || u>=1) continue;
            float side=Hash(i+74)*2-1;
            V3 at=pose.base+x*(side*(8+2*u))+z*(1+4*Hash(i+171));
            at.y=std::max(d.groundY,at.y+10*Hash(i+43))+u*(3+Hash(i+32)*3);
            float size=.08f+.21f*Hash(i+45);
            r.Mark(Decal::Glint,at,r.cameraRight*size,(Up+x*side)*size*3.3f,
                   Color::Hex(0xff7434,std::sin(PI*u)));
        }
    }
    V3 throat=p+Up*4.36f+z*2.06f;
    r.Mark(Decal::Halo,throat,x*6,Up*(3.52f*open),Color::Hex(0xdc0909,.38f*open*color));
    for(float s:{-1.f,1.f}) {
        V3 at=p+Up*6.87f+x*(s*5.15f)+z*3.63f;
        r.Mark(Decal::Halo,at,x*3.f,Up*3.f,Color::Hex(0xff1300,.54f*color));
        r.Mark(Decal::Glint,at,x*.69f,Up*1.14f,Color::Hex(0xffde92,color));
    }
    for(int i=0;i<68;++i) {
        float phase=std::fmod(Hash(i)+t*(.16f+.22f*Hash(i+81)),1.f);
        float side=Hash(i+21)*2-1;
        V3 at=p+x*(side*(11-3*phase)+.43f*std::sin(phase*11+i))+
            Up*(phase*13)+z*(1+6*Hash(i+134));
        if(!closeUp && at.y<d.groundY) continue;
        float size=.075f+.163f*Hash(317+i);
        r.Mark(Decal::Glint,at,r.cameraRight*size,(Up+x*side)*size*2.8f,
               Color::Hex(0xff9455,color*std::sin(phase*PI)));
    }
}

namespace {

// A short, damped recoil on impacts only; no continuous camera shake.
float Recoil(float t)
{
    return t<0 ? 0 : std::sin(51*t)*std::exp(-12*t);
}

void Fragments(Renderer &r,float t)
{
    // Ballistic ash from the first rupture, then chips knocked off by
    // the jaw. Use camera-relative depths to retain parallax on the pull.
    for(int i=0;i<92;++i) {
        float launch=(i%2 ? 2.51f : 3.67f)+.47f*Hash(i+41);
        float u=(t-launch)*(.74f+.55f*Hash(i+63));
        if(u<=0 || u>=1) continue;
        float z=3+Hash(i+72)*4;
        float x=(i%4<2 ? -1.f : 1.f)*(.11f+u*(.44f+Hash(i+21)));
        float y=-.36f+u*(1.2f+Hash(i+31)*1.9f-2.66f*u);
        float spin=12*Hash(i)+u*6;
        float size=(.002f+.011f*Hash(i+82))*std::sin(PI*u)*z;
        V3 at=r.eye+(r.cameraForward+r.cameraRight*x+r.cameraUp*y)*z;
        V3 axis=r.cameraRight*std::cos(spin)+r.cameraUp*std::sin(spin);
        V3 side=Cross(axis,r.cameraForward);
        r.Draw(r.spike,Basis(axis*size,side*size*.43f,r.cameraForward*size,at),
               Color::Hex(i%3 ? 0x0d0c0e : 0xb5b2b0),0,Paint::Flat);
    }
}

void Finale(Renderer &r,const Shrine &stage)
{
    const float t=stage.age-7.60f;
    const float rush=1-std::exp(-t*5.7f),arc=Ease(0,1.5f,t);
    const float kick=Recoil(t)+.46f*Recoil(t-.46f)+.31f*Recoil(t-.77f);
    r.View({-3.5f+5.3f*arc,2.4f+.92f*arc,10.9f+10.65f*rush},
           {0,4.4f+1.05f*rush+.50f*kick,1},{.066f*(1-rush)+.021f*kick,1,0});
    DrawShrine(r,stage,true);
    Caster(r,{0,2.61f,3.14f},PI,stage.age);
    for(int i=0;i<3;++i) {
        float u=(t-.25f-.26f*i)*3.4f;
        if(u<=0 || u>1) continue;
        float a=i==1 ? -.42f : .28f+.16f*i;
        V3 axis=r.cameraRight*std::cos(a)+r.cameraUp*std::sin(a);
        V3 cross=Cross(axis,r.cameraForward);
        float length=Ease(0,.37f,u),fade=1-Ease(.37f,1,u);
        V3 center=r.eye+r.cameraForward*9+cross*(i==1 ? 1.43f : -1.3f+.35f*i);
        V3 at=center-axis*((1-length)*8);
        Streak(r,at,axis,21*length,.077f*fade,fade);
        for(int j=1;j<=3;++j)
            Streak(r,at+cross*(.104f*j*j),axis,(17-3*j)*length,.014f*fade,fade);
        r.Mark(Decal::Glint,at+axis*(length*7),axis*3,cross*2,Color::Hex(0xffecbd,fade));
    }
}

} // namespace

bool DrawExpansion(Renderer &r,const Shrine &d)
{
    const float t=d.age;
    if(t>=9.1f) return false;
    const float w=float(r.width),h=float(r.height);
    const float bars=std::max(0.f,(h-w*.45f)*.5f);
    const V3 eye=r.eye,forward=r.cameraForward,up=r.cameraUp;
    const float fov=r.fovDegrees;
    Shrine stage=d;
    stage.origin={};
    stage.yaw=PI;
    r.SetFov(54);
    r.InkVeil(t);
    if(t<Shrine::Emerge) {
        const float push=Ease(0,.88f,t),pull=Ease(.92f,1.35f,t);
        float y=1.02f-.25f*(push-pull);
        r.View({0,y,5.9f-4.12f*push+3.2f*pull},{0,y,0});
        Caster(r,{},PI,t);
        r.InkVeil(t,true);
        float cover=Ease(.74f,.85f,t)*(1-Ease(.88f,.98f,t));
        if(cover>0) r.Rect(0,0,w,h,0,0,0,cover);
    } else if(t<2.12f) {
        // Keep the foundation below the frame. Only the roof clears
        // the horizon on the first choir attack, then rush past it.
        float lift=Ease(Shrine::Emerge,1.82f,t);
        stage.origin.y=-22.7f+16.1f*lift;
        r.View({0,1,36-19*lift},{0,1+.26f*Recoil(t-Choir),0});
        DrawShrine(r,stage,true);
        r.InkVeil(t,true);
    } else if(t<3.887f) {
        r.View({0,3.44f,10.12f},{0,3.44f,0});
        Fragments(r,t);
        if(t>=3.31f) r.InkVeil(t,true);
    } else if(t<6.86f) {
        const float pull=Ease(4.02f,4.55f,t),wide=Ease(4.53f,5.77f,t);
        // Keep the bones on the steps. Follow the sound of the rush with
        // a dolly back to the roofline, never a mesh attached to the eye.
        const float reveal=Ease(5.50f,6.30f,t);
        const float kick=.21f*Recoil(t-3.89f)+.13f*Recoil(t-Shrine::Skulls)+.34f*Recoil(t-6.45f);
        r.View({-2.6f*reveal,3.44f-1.18f*wide+.68f*reveal,10.12f+1.03f*pull+2.44f*wide+7.8f*reveal},
               {0,3.56f+.41f*pull-.03f*wide+kick+1.57f*reveal,reveal});
        DrawShrine(r,stage,true);
        // The incisors actually occlude the caster. The first sliver of
        // the seal is uncovered by the jaw, not by toggling the actor.
        Caster(r,{0,2.61f,1.43f+1.71f*Ease(3.96f,4.28f,t)},PI,t);
        if(t<5.57f) Fragments(r,t);
        if(t<5.57f || t>=6.37f) r.InkVeil(t,true);
    } else if(t>=7.60f) {
        Finale(r,stage);
        r.InkVeil(t,true);
    }
    Bars(r,bars);
    r.SetFov(fov);
    r.View(eye,eye+forward,up);
    return true;
}

void DrawSlashes(Renderer &r,const Simulation &game,const Shrine &d)
{
    if(!d.Active() || d.age<Choir) return;
    auto &v=r.cutVertices;
    v.clear();
    auto stroke=[&](const cuts::Stroke &line) {
        // Only reject geometry here; the world endpoints never depend on
        // the eye. Suppress a ribbon passing directly through the lens.
        const V3 a=line.start,b=line.end,side=line.side;
        if(Dot(a-r.eye,r.cameraForward)<-.2f && Dot(b-r.eye,r.cameraForward)<-.2f) return;
        const V3 delta=b-a;
        const float t=std::clamp(Dot(r.eye-a,delta)/std::max(.0001f,LenSq(delta)),0.f,1.f);
        const float nearFade=Ease(.42f,1.72f,Len(a+delta*t-r.eye));
        if(nearFade<=0) return;
        const bool surface=line.layer==cuts::Layer::Ground || line.layer==cuts::Layer::Wall;
        const Color ink{line.light,surface ? 1.1f : 1.5f,
                        surface && !game.arena.shards.empty() ? 1.f : 0.f,line.opacity*nearFade};
        const Vertex p{a-side,Up,ink,0,0},q{a+side,Up,ink,0,1};
        const Vertex s{b-side,Up,ink,1,0},u{b+side,Up,ink,1,1};
        v.insert(v.end(),{p,q,s,s,q,u});
    };
    cuts::Field(game.arena,d,stroke);
    for(size_t i=0;i<game.bots.size();++i) {
        const auto &bot=game.bots[i];
        if(!bot.alive || bot.kicked || bot.spectator || (bot.peerId && bot.peerId==d.peerId)) continue;
        cuts::Cleave(bot.pos,bot.peerId ? 100+bot.peerId : int(i),d,stroke);
    }
    if(d.peerId && !game.spectator && !game.respawn)
        cuts::Cleave(game.player,153,d,stroke);
    r.DrawCuts(v);
}

} // namespace tee::art
