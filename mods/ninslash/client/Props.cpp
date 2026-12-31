#include "Art.h"

namespace ninslash::art {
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

    void draw(const Actor &actor, Color hand) const {
        const auto kind=actor.held;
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
        DrawHand(r,actor,grasp,hand,s);
    }
};

} // namespace

void DrawHeldItem(Renderer &r, const Actor &actor, V3 center, Color hand)
{
    if(SwingWeapon(actor.held)) {
        DrawMallet(r,actor,center,hand);
        return;
    }
    const bool fp = actor.firstPerson;
    // Recoil only moves the held model. A fast initial snap settles into
    // a short overshoot, with a longer recovery on heavy launchers.
    const bool heavy=actor.held==Grenade || actor.held==Bazooka || actor.held==Shotgun ||
        actor.held==Cluster || (module::Valid(actor.held) && module::Frame(actor.held)==1);
    const bool rapid=actor.held==Gun || actor.held==Flamer || actor.held==Cryo || actor.held==Chainsaw;
    const float recovery=heavy ? .24f : rapid ? .115f : .175f;
    const float u=std::clamp(actor.attackAge/recovery,0.f,1.f);
    const float kick=(heavy ? 1.38f : rapid ? .72f : 1.f)*(1-u)*(1-u)*std::cos(u*3.8f);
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
    if(module::Spin(actor.held)) {
        const float turn=actor.attackAge<.27f ? actor.clock*19.f : .42f;
        const V3 axis=vertical*std::cos(turn)+right*std::sin(turn);
        const V3 hub=toy.point(.41f,.13f);
        const V3 grip=toy.point(-.37f,-.16f);
        Rod(r,grip,hub,.115f*s,Color::Hex(0x344652),.019f*s);
        DrawWeaponModel(r,actor.held,hub+axis*(.14f*s),axis,ahead,.83f*s,actor.attackAge);
        DrawHand(r,actor,grip,hand,s);
        return;
    }
    if(actor.held>=ArcPistol) {
        const bool thrown=actor.held==Shuriken || actor.held==Boomerang;
        const float sweep=thrown ? std::min(actor.attackAge/.33f,1.f)*PI : 0;
        const V3 grip=toy.point(-.39f+.54f*std::sin(sweep),-.20f);
        if(!thrown || actor.attackAge>.21f)
            DrawWeaponModel(r,actor.held,thrown ? grip+vertical*(.25f*s) : mount,
                            ahead,vertical,thrown ? .65f*s : s,actor.attackAge);
        DrawHand(r,actor,grip,hand,s);
        if(thrown || actor.held==Chainsaw) return;
    } else toy.draw(actor,hand);

    if(actor.attackAge<.078f) {
        const V3 at = toy.point(nose+.1f,.05f);
        Color flare = (actor.held==Rifle || actor.held==Cryo || actor.held==ArcPistol) ? Color::Hex(0x3fbfff,.71f) : Color::Hex(0xffbd36,.74f);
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
    const auto *sprite = ninslash::assets::FindSprite(name);
    if(!sprite) return;
    const auto &texture = sprite->atlas==ninslash::assets::Atlas::Tee ? r.teeSkin : r.gameAtlas;
    const auto uv = ninslash::assets::Uv(*sprite,texture.width,texture.height);
    r.Sprite(texture,at,across,up,uv,tint,translucent);
}

void DrawPickups(Renderer &r, const Simulation &game)
{
    constexpr const char *names[] = {
        "weapon_hammer_body","weapon_gun_body","weapon_shotgun_body","weapon_grenade_body","weapon_laser_body"
    };
    for(const auto &p : game.pickups) {
        if(!p.visible) continue;
        const bool prop = p.type==PickupType::WeaponItem;
        const float phase = game.time*2.36f+p.pos.x*.86f;
        V3 at = p.pos+Up*(.782f+.072f*std::sin(phase));
        const float distance = Dot(at-r.eye,r.cameraForward);
        if(distance < .75f || (game.firstPerson && distance < 1.48f)) continue;
        if(prop && p.weapon>=ArcPistol) {
            const float a=phase*.39f;
            DrawWeaponModel(r,p.weapon,at,{std::cos(a),0,std::sin(a)},Up,.92f);
            const float size=1.44f+.12f*std::sin(phase);
            r.Mark(Decal::Ring,p.pos+Up*.035f,{size,0,0},{0,0,size},Color::Hex(0x5bffe0,.68f),.055f);
            continue;
        }
        const char *name = prop ? names[p.weapon] :
            (p.type==PickupType::HealthItem ? "pickup_health" : "pickup_armor");
        const auto &rect = ninslash::assets::FindSprite(name)->packed;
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

} // namespace ninslash::art
