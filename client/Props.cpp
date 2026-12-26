#include "Art.h"
#include "Motion.h"
#include "Visibility.h"

namespace tee::art {
namespace {

// The silhouettes and paint accents of the four ranged items are built out
// of rounded, inked solids. All dimensions use the same art-space basis; the
// view model is just a smaller copy seen from the other side.
struct Toy {
    Renderer &r;
    V3 at, ahead, up, side;
    float s;

    V3 point(float x, float y, float z=0) const {
        return at + (ahead*x+up*y+side*z)*s;
    }
    void part(float x, float y, float length, float height, float width,
              uint32_t rgb, float edge = .024f, float lean = 0) const {
        const V3 h = up*std::cos(lean)+ahead*std::sin(lean);
        const V3 l = ahead*std::cos(lean)-up*std::sin(lean);
        r.Draw(r.block,Basis(side*(s*width),h*(s*height),-l*(s*length),point(x,y)),
               Color::Hex(rgb),edge*s,Paint::Satin);
    }
    void round(float x, float y, float len, float diameter, uint32_t rgb) const {
        Rod(r,point(x-len*.5f,y),point(x+len*.5f,y),s*diameter,
            Color::Hex(rgb),s*.017f,Paint::Satin);
    }

    void blade() const {
        round(-.32f,0,.62f,.15f,0x24232d);
        for(int i=0;i<4;++i) round(-.55f+i*.132f,0,.048f,.163f,0x575762);
        round(-.63f,0,.075f,.185f,0xffbc45);
        part(0,0,.1f,.49f,.27f,0x322943);
        part(.042f,0,.055f,.42f,.255f,0xffbb3a,.011f);
        part(.8f,0,1.52f,.192f,.097f,0xb7c0ca);
        part(.8f,-.063f,1.52f,.068f,.111f,0xf4ffff,.004f);
        // A single raked point keeps the spine straight without stair steps.
        r.Draw(r.spike,Basis(-side*(.108f*s),up*(.194f*s),
               (ahead*.33f+up*.097f)*s,point(1.663f,.047f)),
               Color::Hex(0xe1eff5),.014f*s,Paint::Satin);
        part(.13f,0,.126f,.212f,.128f,0xffbf48,.01f);
    }

    void draw(Weapon kind, Color hand) const {
        constexpr uint32_t white = 0xe7e6df, steel = 0xa9b1be, dark = 0x44485b;
        V3 grasp = point(-.24f,-.155f);
        switch(kind) {
        case Gun:
            part(-.255f,-.19f,.232f,.54f,.215f,0xd6db44,.024f,.47f);
            part(.037f,.046f,1.072f,.285f,.3f,white,.026f,.02f);
            part(-.115f,.21f,.83f,.075f,.246f,steel,.013f);
            part(.295f,.27f,.085f,.08f,.11f,0xf2ce5d,.012f);
            round(.55f,.063f,.17f,.242f,dark);
            grasp = point(-.28f,-.237f,.013f);
            break;
        case Shotgun:
            part(-.55f,-.08f,.61f,.319f,.247f,0x935d29,.024f,.20f);
            part(-.405f,-.01f,.42f,.205f,.283f,0xd59c46,.016f,-.20f);
            part(.158f,.03f,1.07f,.269f,.302f,white);
            part(.28f,-.115f,.651f,.18f,.339f,0xb37c31,.019f,-.04f);
            part(.48f,.19f,.125f,.063f,.16f,dark,.013f);
            round(.763f,.031f,.232f,.278f,dark);
            grasp = point(-.28f,-.12f);
            break;
        case Grenade:
            part(-.582f,.025f,.595f,.402f,.342f,0xf2292f,.027f,-.058f);
            part(-.63f,.175f,.382f,.118f,.3f,0xff563d,.006f,-.05f);
            part(.128f,.044f,1.16f,.385f,.366f,white,.028f);
            part(.087f,.252f,.54f,.067f,.28f,steel,.014f);
            part(.72f,.04f,.197f,.479f,.425f,0xd32c3c,.024f,-.24f);
            grasp = point(-.167f,-.186f);
            break;
        case Rifle:
            part(-.824f,.01f,.25f,.432f,.338f,0x2261ec,.027f);
            part(-.558f,.011f,.286f,.18f,.181f,dark,.018f);
            part(.085f,.07f,1.175f,.377f,.318f,white);
            part(-.34f,-.117f,.201f,.433f,.231f,0x265bde,.024f,.51f);
            part(.238f,-.16f,.293f,.168f,.298f,0x323b4e,.016f);
            for(int j=0;j<3;++j)
                part(.395f+.083f*j,.066f,.035f,.425f,.356f,dark,.007f);
            part(.769f,.027f,.167f,.471f,.389f,0xa7b0c4);
            round(.89f,.04f,.15f,.239f,0x328afa);
            grasp = point(-.37f,-.161f);
            break;
        default: return;
        }
        Oval(r,grasp,V3{.376f,.32f,.377f}*s,hand,s*.037f);
    }
};

void NinjaTrail(Renderer &r,const Actor &actor,V3 center)
{
    constexpr float duration=1.f/6;
    if(actor.attackAge<0 || actor.attackAge>=duration) return;
    constexpr const char *frames[]={
        "weapon_ninja_muzzle1","weapon_ninja_muzzle2","weapon_ninja_muzzle3"
    };
    // Attach the sprite's leading edge to the dash, not to the camera.
    // Roll about the dash axis so the long edge stays in the movement plane.
    const V3 dir=LenSq(actor.dashDirection)>.5f ? actor.dashDirection : actor.look;
    const V3 normal=Normalize(r.eye-center);
    V3 transverse=Cross(normal,dir);
    const float sideView=Len(transverse);
    transverse=sideView<.001f ? r.cameraRight : transverse/sideView;
    const float phase=actor.attackAge/duration;
    const float alpha=std::min(1.f,(1-phase)*5)*(.48f+.52f*sideView);
    const float length=(3.35f+sideView*1.05f)*std::clamp(phase*5,.35f,1.f);
    const V3 at=center-dir*(length*.45f);
    Picture(r,frames[int(phase*6)%3],at,dir*length,transverse*(length*4/7),
            Color::Hex(0xffffff,alpha),true);
}

void DrawNinja(Renderer &r,const Actor &actor,V3 center,Color hand)
{
    const bool fp=actor.firstPerson;
    const float age=actor.attackAge;
    if(fp && age>=.31f) return;
    const V3 forward=fp ? r.cameraForward : V3{std::sin(actor.heading),0,-std::cos(actor.heading)};
    const V3 right=fp ? r.cameraRight : Cross(forward,Up);
    const V3 up=fp ? r.cameraUp : Up;
    auto orient=[&](V3 p) { return right*p.x+up*p.y+forward*p.z; };
    auto sample=[&](float t){ return motion::SampleBlade(t,actor.look.y,fp); };
    const auto pose=sample(age);
    const float scale=pose.size;
    const V3 grip=center+orient(pose.palm);
    const V3 axis=orient(pose.axis),vertical=orient(pose.spine);
    Toy sword{r,grip+axis*(.28f*scale),axis,vertical,Cross(axis,vertical),scale};
    sword.blade();
    Oval(r,grip,V3{.38f,.35f,.38f}*scale,hand,scale*.036f);
    if(!fp) NinjaTrail(r,actor,center);
    if(age>.068f && age<.205f) {
        // A short afterimage on the tip traces the rising cut independently
        // of the longer, world-space dash plume.
        const float strength=std::min({1.f,(age-.068f)*35,(.205f-age)*25});
        V3 last=center+orient(pose.Tip());
        for(int i=1;i<=10;++i) {
            const V3 next=center+orient(sample(age-i*.0036f).Tip());
            const V3 edge=next-last;
            const float fade=strength*(1-i/11.f);
            const V3 normal=Normalize(Cross(r.cameraForward,edge));
            if(LenSq(edge)>.000001f && LenSq(normal)>.5f)
                r.Mark(Decal::Shadow,(last+next)*.5f,edge*1.35f,normal*(.122f*scale*fade),
                       Color::Hex(0xbbf7ff,fade),.55f);
            last=next;
        }
        const float glow=scale*.49f*strength;
        r.Mark(Decal::Glint,sword.point(1.64f,0),r.cameraRight*glow,r.cameraUp*glow,Color::Hex(0xc2ffff));
    }
}

} // namespace

void DrawHeldItem(Renderer &r, const Actor &actor, V3 center, Color hand)
{
    if(actor.held==Ninja) {
        DrawNinja(r,actor,center,hand);
        return;
    }
    if(actor.held==Hammer) {
        DrawMallet(r,actor,center,hand);
        return;
    }
    const bool fp = actor.firstPerson;
    const float kick = std::max(0.f,1-actor.attackAge/.165f);
    const float s = fp ? .352f : 1;
    const V3 across = fp ? r.cameraRight : V3{std::cos(actor.heading),0,std::sin(actor.heading)};
    V3 ahead = fp ? Normalize(r.cameraForward-r.cameraRight*.175f+r.cameraUp*.11f) : actor.look;
    V3 vertical = Normalize(Cross(across,ahead));
    V3 right = Cross(ahead,vertical);
    const float nose = actor.held==Gun ? .64f : .88f;
    V3 mount = fp ? r.eye+r.cameraForward*.804f+across*.353f-r.cameraUp*.267f :
        center+right*.945f+ahead*(1.19f-nose)-Up*.118f;
    mount += (-ahead*.13f+vertical*.055f)*(kick*s);
    ahead = Normalize(ahead+vertical*(kick*.17f));
    vertical = Cross(right,ahead);
    const Toy toy{r,mount,ahead,vertical,right,s};
    toy.draw(actor.held,hand);

    if(actor.attackAge<.078f) {
        const V3 at = toy.point(nose+.1f,.05f);
        Color flare = actor.held==Rifle ? Color::Hex(0x3fbfff,.71f) : Color::Hex(0xffbd36,.74f);
        r.Mark(Decal::Halo,at,r.cameraRight*s,r.cameraUp*s,flare);
        if(actor.held==Gun || actor.held==Shotgun) {
            const float t = actor.attackAge/.078f;
            const float size = s*(.57f-.24f*t);
            r.Mark(Decal::Glint,at,r.cameraRight*size,r.cameraUp*size,Color::Hex(0xffefab));
        }
    }
}

void Picture(Renderer &r, std::string_view name, V3 at, V3 across, V3 up, Color tint, bool translucent)
{
    const auto *sprite = tee3d::assets::FindSprite(name);
    if(!sprite) return;
    const auto &texture = sprite->atlas==tee3d::assets::Atlas::Tee ? r.teeSkin : r.gameAtlas;
    const auto uv = tee3d::assets::Uv(*sprite,texture.width,texture.height);
    r.Sprite(texture,at,across,up,uv,tint,translucent);
}

void DrawPickups(Renderer &r, const Simulation &game)
{
    const Visibility view(r);
    constexpr const char *names[] = {
        "weapon_hammer_body","weapon_gun_body","weapon_shotgun_body","weapon_grenade_body","weapon_laser_body"
    };
    for(const auto &p : game.pickups) {
        if(!p.visible) continue;
        const bool prop = p.type==PickupType::WeaponItem;
        const float phase = game.time*2.36f+p.pos.x*.86f;
        V3 at = p.pos+Up*(.782f+.072f*std::sin(phase));
        const float distance = Dot(at-r.eye,r.cameraForward);
        if(distance < .75f || (game.firstPerson && distance < 1.48f) || !view.Contains(at,2.5f)) continue;
        if(prop && p.weapon==Ninja) {
            const V3 axis=Normalize(r.cameraRight+r.cameraUp*.38f);
            Toy sword{r,at-axis*.52f,axis,Cross(axis,r.cameraForward),-r.cameraForward,.9f};
            sword.blade();
            const float shine=.22f+.13f*std::sin(phase*2);
            r.Mark(Decal::Glint,sword.point(1.56f,0)-r.cameraForward*.066f,
                   r.cameraRight*shine,r.cameraUp*shine,Color::Hex(0xfff2ae));
            continue;
        }
        const char *name = prop ? names[p.weapon] :
            (p.type==PickupType::HealthItem ? "pickup_health" : "pickup_armor");
        const auto &rect = tee3d::assets::FindSprite(name)->packed;
        const float w = prop ? 1.85f : 1.36f;
        const float h = w*rect.height/rect.width;
        const V3 x = r.cameraRight, y = r.cameraUp;
        Picture(r,name,at,x*w,y*h);
        const float twinkle = std::pow(.5f+.5f*std::cos(phase*1.42f),6.f);
        if(twinkle>.035f) {
            float size = .06f+.217f*twinkle;
            r.Mark(Decal::Glint,at+x*(w*.343f)+y*(h*.414f)-r.cameraForward*.025f,
                   x*size,y*size,Color::Hex(0xfff7ca,twinkle));
        }
    }
}

} // namespace tee::art
