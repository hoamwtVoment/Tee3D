#include "Art.h"
#include "Tuning.h"
#include "Motion.h"

namespace ninslash::art {
namespace {

void Foot(Renderer &r, const Actor &actor, V3 side, V3 front, float sign, Color color)
{
    const float speed = std::min(1.f,std::hypot(actor.velocity.x,actor.velocity.z)/tuning::GroundSpeed);
    const float swing = sign*std::sin(actor.phase)*speed;
    const float lift = std::max(0.f,sign*std::cos(actor.phase))*speed;
    const V3 travel = Normalize(V3{actor.velocity.x,0,actor.velocity.z});
    const V3 origin = actor.at + side*(sign*(actor.airborne ? .47f : .378f)) + front*(actor.airborne ? 0.f : .12f);
    const float tilt = actor.airborne ? .38f*sign : .24f*lift;
    const V3 toes = Normalize(front+side*(sign*.18f));
    const V3 x = Cross(toes,Up);
    const V3 z = -toes*std::cos(tilt) - Up*std::sin(tilt);
    const V3 y = Cross(z,x);
    const V3 motion = actor.airborne ? front*(.18f*sign)-Up*.015f :
        travel*(.32f*swing) + Up*(.20f*lift);
    const V3 at = origin + Up*.222f + motion;
    if(!actor.outfit.tee) {
        const int style=actor.outfit.part[Feet];
        if(style==1) {
            for(int i=-1;i<=1;i++)
                r.Draw(r.head,Basis(x*.135f,y*.27f,z*.57f,at+x*(i*.16f)-Up*.04f),color,.028f);
            return;
        }
        if(style==2) {
            r.Draw(r.block,Basis(x*.57f,y*.15f,z*.71f,at-Up*.104f),Color::Hex(0x212433),.029f);
            r.Draw(r.block,Basis(x*.52f,y*.26f,z*.66f,at+Up*.025f),color,.032f);
            return;
        }
        r.Draw(r.head,Basis(x*.51f,y*.32f,z*.66f,at-Up*.02f),color,.04f);
        return;
    }
    r.Draw(r.sphere,Basis(x*.699f,y*.356f,z*.914f,at),color,.044f);
}

// Rebuild the separate head, topper, eyes and belted suit of the
// Ninslash default and robo skins in the actor's local frame.
void Ninslash(Renderer &r, const Actor &actor, V3 body, V3 side, V3 front, Color suit, float hit)
{
    const auto &parts=actor.outfit.part;
    const int head=parts[Head],hat=parts[Topper],eyes=parts[Eyes],mask=parts[Mask],torso=parts[Body];
    auto dye=[&](Part id) { return Mix(Color::Hex(actor.outfit.rgb[id]),{},hit*.7f); };
    const Color dark=Color::Hex(0x171421), metal=Color::Hex(0xbcc9d7);
    const Color skin=dye(Head),hair=dye(Topper),iris=dye(Eyes),cloth=dye(Mask);
    auto box=[&](V3 p,V3 size,Color c,float ink) {
        r.Draw(r.head,Basis(side*size.x,Up*size.y,-front*size.z,p),c,ink);
    };
    const V3 chest=body-Up*.44f;
    if(torso==2 || torso==3) {
        box(chest,{1,.71f,.81f},suit,.045f);
        for(float s : {-1.f,1.f})
            box(chest+side*(s*.456f)+Up*.09f,{.23f,.41f,.74f},torso==2 ? metal : dark,.026f);
        box(chest+front*.41f,{.32f,.18f,.05f},torso==2 ? dark : Color::Hex(0x51efc8),.021f);
    } else if(torso==5) {
        Oval(r,chest,{.69f,.76f,.56f},dark,.03f);
        for(int i=-1;i<=1;i++)
            box(chest+Up*(.162f*i),{.83f-.08f*std::abs(i),.106f,.68f},suit,.023f);
    } else {
        Oval(r,chest,{.91f,.81f,.77f},suit,.045f);
    }
    if(torso!=4 && torso!=5) {
        box(chest-Up*.14f,{.95f,torso==1 ? .29f : .16f,.8f},torso==0 ? Color::Hex(0x905332) : dark,.023f);
        box(chest-Up*.14f+front*.41f,{torso==1 ? .34f : .19f,.14f,.07f},Color::Hex(0xffc052),.018f);
    }

    const float angle=std::asin(std::clamp(actor.look.y,-.9f,.9f))*.48f;
    const V3 gaze=front*std::cos(angle)+Up*std::sin(angle);
    const V3 up=Cross(side,gaze);
    const V3 center=body+Up*.236f;
    auto part=[&](const Mesh &mesh,float x,float y,float z,V3 size,Color c,float ink,float roll=0.f) {
        const V3 a=side*std::cos(roll)+up*std::sin(roll);
        const V3 b=up*std::cos(roll)-side*std::sin(roll);
        r.Draw(mesh,Basis(a*size.x,b*size.y,-gaze*size.z,center+side*x+up*y+gaze*z),c,ink);
    };
    part(r.head,0,0,0,{1.31f,1.06f,1.14f},skin,.049f);
    if(head==1 || head==2 || head==5) {
        for(float s : {-1.f,1.f}) {
            if(head==1) {
                part(r.head,s*.43f,.61f,0,{.078f,.44f,.078f},skin,.018f,-s*.35f);
                part(r.sphere,s*.503f,.805f,0,{.175f,.175f,.175f},skin,.02f);
            } else if(head==2) {
                part(r.sphere,s*.67f,-.035f,.03f,{.46f,.57f,.25f},skin,.036f);
                part(r.sphere,s*.737f,-.037f,.118f,{.207f,.32f,.08f},Mix(skin,dark,.35f),.014f);
            } else {
                part(r.head,s*.65f,0,0,{.16f,.43f,.43f},metal,.032f);
                part(r.head,s*.735f,0,0,{.03f,.21f,.21f},iris,0);
            }
        }
    }
    if(head==4) {
        for(float s : {-1.f,1.f})
            part(r.head,s*.55f,-.15f,.31f,{.24f,.58f,.41f},metal,.03f,s*.18f);
        part(r.head,0,.31f,.5f,{.93f,.24f,.16f},dark,.02f);
    }
    if(head==5 || head==3) {
        if(head==3) part(r.head,0,-.35f,.47f,{.68f,.31f,.24f},skin,.023f);
        for(int i=-1;i<=1;i++)
            part(r.head,i*.12f,-.33f,head==3 ? .595f : .55f,{.044f,.142f,.044f},dark,0);
    } else {
        part(r.sphere,-.084f,-.306f,.56f,{.057f,.103f,.041f},dark,0,-.3f);
    }

    // Toppers share the same pivot so a head change keeps hats aligned.
    if(hat!=1) {
        part(r.head,0,.376f,-.014f,{1.39f,.46f,1.26f},hair,.044f);
        if(hat==0 || (hat>=2 && hat<=5) || hat==9 || hat==10) {
            part(r.head,0,.093f,-.335f,{1.34f,.76f,.62f},hair,.029f);
            if(hat!=2) for(int i=-2;i<=2;i++) {
                const float length=hat==5 ? .36f+.077f*i : .275f+.073f*(i%2);
                part(r.head,i*.212f,.281f,.58f-.024f*i*i,{.207f,length,.162f},hair,.013f,hat==3 ? .37f : -.37f);
            }
            if(hat==3 || hat==10)
                part(r.head,.49f,.441f,0,{.42f,.48f,.84f},hair,.025f,-.41f);
            if(hat==4)
                for(float s : {-1.f,1.f})
                    part(r.sphere,.58f*s,.25f,-.1f,{.49f,.57f,.93f},hair,.035f);
        } else if(hat==6 || hat==13) {
            part(r.sphere,0,.45f,0,{1.96f,.16f,1.81f},hair,.037f);
            if(hat==6) {
                part(r.head,0,.67f,0,{1.04f,.59f,1.02f},hair,.032f);
                part(r.head,0,.57f,0,{1.09f,.13f,1.07f},Color::Hex(0xd64e45),.014f);
            } else {
                for(int i=0;i<5;i++)
                    part(r.sphere,0,.51f+i*.071f,0,{1.67f-.31f*i,.2f,1.58f-.29f*i},hair,.011f);
            }
        } else if(hat==7 || hat==14) {
            for(float s : {-1.f,1.f}) {
                part(r.head,s*.497f,.605f,0,{.29f,.53f,.31f},hair,.028f,-s*.48f);
                if(hat==7) part(r.head,s*.614f,.81f,0,{.155f,.27f,.175f},metal,.017f,-s*.18f);
                else part(r.sphere,s*.519f,.648f,.15f,{.127f,.25f,.05f},skin,0,-s*.48f);
            }
        } else if(hat==8) {
            part(r.head,0,.246f,.55f,{1.32f,.105f,.61f},hair,.027f);
            part(r.head,0,.427f,.627f,{.195f,.185f,.052f},Color::Hex(0xf6c25b),.014f);
        } else {
            part(r.head,0,.31f,0,{1.47f,.22f,1.33f},Mix(hair,{},.24f),.024f);
            if(hat==12) part(r.sphere,0,.711f,0,{.35f,.35f,.35f},hair,.027f);
        }
    }

    const float phase=std::fmod(actor.clock+std::abs(actor.at.x)*.13f,4.6f);
    const float blink=actor.hurt>0 ? .19f : std::clamp(std::abs(phase-3.f)*18.f,.09f,1.f);
    const bool visor=eyes>=11 && eyes<=14;
    if(visor) part(r.head,0,.015f,.47f,{1.23f,.43f,.31f},dark,.025f);
    for(float s : {-1.f,1.f}) {
        const float x=s*.235f;
        if(eyes==10) continue;
        if(visor || (eyes==15 && s<0)) {
            const float tilt=eyes==12 ? -.32f*s : eyes==13 ? .35f*s : 0;
            part(r.head,x,.017f,.63f,{eyes==14 ? .19f : .36f,.14f*blink,.05f},iris,.011f,tilt);
            if(eyes!=11) part(r.head,x,.017f,.658f,{.044f,.138f*blink,.023f},dark,0,tilt);
        } else if(eyes==1 || eyes==3 || eyes==8 || eyes==16) {
            const float angleEye=eyes==1 ? -.55f*s : eyes==16 ? -.29f*s : 0;
            part(r.sphere,x,0,.57f,{.36f,(eyes==3 ? .14f : .28f)*blink,.17f},iris,.021f,angleEye);
            if(eyes!=8) part(r.sphere,x,0,.65f,{.085f,.088f*blink,.04f},eyes==16 ? Color::Hex(0xff3125) : metal,0);
        } else {
            const bool goggles=eyes>=5 && eyes<=7;
            const Mesh &lens=(eyes==18 || eyes==7 || hat==9) ? r.head : r.sphere;
            const float height=(eyes==17 ? .1f : eyes==6 ? .23f : .32f)*blink;
            const float tilt=eyes==4 ? -s*.45f : 0;
            const Color white=eyes==19 ? Color::Hex(0xffdb73) : Color{};
            part(lens,x,-.022f,.592f,{.337f,height,.137f},goggles ? iris : white,goggles || hat==9 ? .047f : .023f,tilt);
            Color pupil=goggles ? metal : eyes==2 && s<0 ? Color::Hex(0x36b9df) : iris;
            if(eyes==9) pupil=s<0 ? Mix(iris,Color::Hex(0xf744a7),.7f) : Mix(iris,Color::Hex(0x21cdb1),.7f);
            if(blink>.35f) part(lens,x-s*.037f,-.022f,.655f,{.151f,height*.55f,.052f},pupil,0,tilt);
            if(eyes==4) part(r.head,x,.117f,.68f,{.36f,.06f,.05f},dark,0,tilt);
        }
    }
    if(mask) {
        part(r.head,0,-.341f,.392f,{1.17f,.32f,.523f},cloth,.032f);
        for(float s : {-1.f,1.f}) {
            part(r.head,s*.615f,-.248f,0,{.111f,.112f,1},cloth,.013f);
            if(mask==2 || mask==4)
                part(r.sphere,s*.33f,-.353f,.634f,{.247f,.246f,.18f},mask==2 ? dark : metal,.019f);
        }
        if(mask==3 || mask==5)
            for(int i=-2;i<=2;i++)
                part(r.head,i*.115f,-.349f,.655f,{.046f,.167f,.031f},mask==3 ? metal : dark,0,mask==5 ? .32f : 0);
        if(mask==2) part(r.head,0,-.387f,.673f,{.303f,.24f,.223f},metal,.022f);
    }
}

void Face(Renderer &r, const Actor &actor, V3 center, V3 side, V3 front)
{
    const float pitch = std::clamp(actor.look.y,-.82f,.9f);
    const V3 gaze = Normalize(front+Up*(.13f+pitch*.72f));
    const float phase = std::fmod(actor.clock + 7.35f + actor.team*.84f + float(std::signbit(actor.at.x))*.53f, 5.3f);
    const float blink = actor.hurt>0 ? .22f : std::clamp(std::abs(phase-3.72f)*17.f,.06f,1.f);
    for(float sign : {-1.f,1.f}) {
        // Each oval follows its own tangent to the ball. The far eye is
        // genuinely occluded on side views; neither eye can leak onto the back.
        const V3 n = Normalize(gaze+side*(.226f*sign));
        const V3 tangent = Normalize(Cross(Up,n));
        const V3 vertical = Cross(n,tangent);
        const V3 at = center+n*.798f;
        const float slant = actor.hurt>0 ? sign*.5f : 0.f;
        const V3 x = tangent*std::cos(slant)+vertical*std::sin(slant);
        r.Draw(r.sphere,Basis(x*.244f,Cross(n,x)*(.48f*blink),n*.121f,at),
               Color::Hex(0x0c0910),0,Paint::Flat);
    }
}

} // namespace

void DrawHand(Renderer &r,const Actor &actor,V3 at,Color color,float scale)
{
    const int style=actor.outfit.tee ? 0 : actor.outfit.part[Hands];
    const V3 front{std::sin(actor.heading),0,-std::cos(actor.heading)};
    const V3 side=Cross(front,Up);
    if(style==1) {
        for(int i=-1;i<=1;i++)
            Oval(r,at+Up*(i*.103f*scale),V3{.35f,.11f,.34f}*scale,color,.024f*scale);
    } else if(style==3) {
        r.Draw(r.block,Basis(side*(.38f*scale),Up*(.34f*scale),-front*(.38f*scale),at),color,.034f*scale);
        Oval(r,at+Up*(.162f*scale),V3{.2f,.09f,.2f}*scale,Color::Hex(0x242837),.01f*scale);
    } else {
        Oval(r,at,V3{.38f,.34f,.39f}*scale,color,.038f*scale);
        if(style==2)
            Oval(r,at-Up*(.105f*scale),V3{.38f,.14f,.39f}*scale,Color::Hex(0x444353),.023f*scale);
    }
}

void DrawActor(Renderer &r, const Actor &actor)
{
    const V3 front{std::sin(actor.heading),0,-std::cos(actor.heading)};
    const V3 side = Cross(front,Up);
    Palette colors = Team(actor.team);
    const auto &rgb=actor.outfit.rgb;
    if(!actor.outfit.tee)
        colors={Color::Hex(rgb[Body]),Color::Hex(rgb[Hands]),Color::Hex(rgb[Feet])};
    if(actor.firstPerson) {
        DrawHeldItem(r,actor,r.eye,colors.hands);
        return;
    }

    const float speed = std::min(1.f,std::hypot(actor.velocity.x,actor.velocity.z)/tuning::GroundSpeed);
    const float gait = actor.airborne ? 0.f : speed*.065f*std::abs(std::cos(actor.phase));
    const float returnBounce = .15f*actor.spawn*std::sin((1-actor.spawn)*PI*2);
    const bool swinging = SwingWeapon(actor.held) && actor.attackAge < motion::SwingTime;
    const float cycle=swinging ? actor.attackAge/motion::SwingTime : 0.f;
    const float sign = actor.hammerFromLeft ? 1.f : -1.f;
    const float follow=std::sin(cycle*2*PI)*std::sin(cycle*PI);
    const V3 body = actor.at+Simulation::BodyOffset+Up*(gait-returnBounce)
                    -side*(sign*follow*.10f) + front*(.136f*std::sin(cycle*PI));
    const float hit = std::clamp(actor.hurt*1.6f,0.f,1.f);
    colors.body = Mix(colors.body,{},hit*.78f);
    colors.feet = actor.jumpSpent ? Color::Hex(0x17151c) : Mix(colors.feet,{},hit*.53f);
    colors.hands = Mix(colors.hands,{},hit*.53f);

    if(actor.outfit.tee) {
        Oval(r,body,{1.6f,1.6f,1.6f},colors.body,.06f);
        Face(r,actor,body,side,front);
    } else {
        Ninslash(r,actor,body,side,front,colors.body,hit);
    }
    for(float s : {-1.f,1.f})
        Foot(r,actor,side,front,s,colors.feet);

    // The hand that isn't on the prop reaches out to meet the hook.
    V3 freeHand = body-side*.779f+front*.17f-Up*.185f;
    if(actor.hooking)
        freeHand = HookHand(actor);
    else if(SwingWeapon(actor.held)) {
        const float travel=swinging ? std::clamp((cycle-.37f)*2.7f,0.f,1.f) : 1.f;
        freeHand=body+side*(sign*.779f*std::cos(travel*PI))+
                 front*(.14f+.66f*std::sin(travel*PI))-Up*.197f;
    }
    DrawHand(r,actor,freeHand,colors.hands);
    if(actor.preview) {
        DrawHand(r,actor,body-side*.779f+front*.14f-Up*.197f,colors.hands);
        return;
    }
    DrawHeldItem(r,actor,body,colors.hands);
}

void DrawShadows(Renderer &r, const Simulation &game)
{
    auto contact = [&](V3 pos, V3 front, bool person) {
        const float floor=game.arena.SurfaceBelow(pos);
        float height = std::max(pos.y-floor,0.f);
        pos.y=floor;
        float weight = 1/(1+height*.38f);
        V3 cast = pos + V3{-.38f,0,.40f}*(1+height);
        // A soft cast and two small darker contacts keep the feet planted.
        r.Shadow(cast,1.23f+height*.07f,1.15f+height*.11f,.30f*weight,.54f);
        r.Shadow(pos,.99f,.85f,.29f*weight);
        if(height < .48f) {
            const V3 side = Cross(front,Up);
            for(float s : {-1.f,1.f})
                r.Shadow(pos+side*(s*.37f)+front*.13f,.48f,.55f,.43f*(1-height/.48f));
            if(person && SwingWeapon(game.weapon))
                r.Shadow(cast+side*.56f-front*.65f,.63f,.62f,.13f);
        }
    };
    if(!game.spectator && game.respawn<=0)
        contact(game.player,{std::sin(game.yaw),0,-std::cos(game.yaw)},true);
    for(const Bot &bot : game.bots)
        if(bot.alive)
            contact(bot.pos,{std::sin(bot.yaw),0,-std::cos(bot.yaw)},false);
    for(const Pickup &p : game.pickups)
        if(p.visible)
            r.Shadow({p.pos.x,game.arena.SurfaceBelow(p.pos),p.pos.z},
                     p.type==PickupType::WeaponItem ? .95f : .59f,.44f,.27f);
}

} // namespace ninslash::art
