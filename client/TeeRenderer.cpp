#include "Art.h"
#include "Tuning.h"
#include "Motion.h"

namespace tee::art {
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
    r.Draw(r.sphere,Basis(x*.699f,y*.356f,z*.914f,at),color,.044f);
}

void Face(Renderer &r, const Actor &actor, V3 center, V3 side, V3 front)
{
    const float pitch = std::clamp(actor.look.y,-.82f,.9f);
    const bool ninja=actor.held==Ninja;
    const V3 gaze = Normalize(front+Up*((ninja ? .265f : .13f)+pitch*.72f));
    const float phase = std::fmod(actor.clock + 7.35f + actor.team*.84f + float(std::signbit(actor.at.x))*.53f, 5.3f);
    const float blink = actor.hurt>0 ? .22f : std::clamp(std::abs(phase-3.72f)*17.f,.06f,1.f);
    for(float sign : {-1.f,1.f}) {
        // Each oval follows its own tangent to the ball. The far eye is
        // genuinely occluded on side views; neither eye can leak onto the back.
        const V3 n = Normalize(gaze+side*((ninja ? .19f : .226f)*sign));
        const V3 tangent = Normalize(Cross(Up,n));
        const V3 vertical = Cross(n,tangent);
        const V3 at = center+n*.798f;
        const float slant = actor.hurt>0 ? sign*.5f : 0.f;
        const V3 x = tangent*std::cos(slant)+vertical*std::sin(slant);
        const float width=ninja ? .255f : .244f;
        const float height=ninja ? .397f : .48f;
        r.Draw(r.sphere,Basis(x*width,Cross(n,x)*(height*blink),n*.121f,at),
               ninja ? Color{} : Color::Hex(0x0c0910),0,Paint::Flat);
    }
}

} // namespace

void DrawActor(Renderer &r, const Actor &actor)
{
    const V3 front{std::sin(actor.heading),0,-std::cos(actor.heading)};
    const V3 side = Cross(front,Up);
    Palette colors = actor.held==Ninja ? NinjaSuit : Team(actor.team);
    if(actor.firstPerson) {
        DrawHeldItem(r,actor,r.eye,colors.hands);
        return;
    }

    const float speed = std::min(1.f,std::hypot(actor.velocity.x,actor.velocity.z)/tuning::GroundSpeed);
    const float gait = actor.airborne ? 0.f : speed*.065f*std::abs(std::cos(actor.phase));
    const float returnBounce = .15f*actor.spawn*std::sin((1-actor.spawn)*PI*2);
    const bool swinging = actor.held==Hammer && actor.attackAge < motion::SwingTime;
    const float cycle=swinging ? actor.attackAge/motion::SwingTime : 0.f;
    const float sign = actor.hammerFromLeft ? 1.f : -1.f;
    const float follow=std::sin(cycle*2*PI)*std::sin(cycle*PI);
    const V3 body = actor.at+Simulation::BodyOffset+Up*(gait-returnBounce)
                    -side*(sign*follow*.10f) + front*(.136f*std::sin(cycle*PI));
    const float hit = std::clamp(actor.hurt*1.6f,0.f,1.f);
    colors.body = Mix(colors.body,{},hit*.78f);
    colors.feet = actor.jumpSpent ? Color::Hex(0x17151c) : Mix(colors.feet,{},hit*.53f);
    colors.hands = Mix(colors.hands,{},hit*.53f);

    // The outline adds .06 to the radius, matching the simulation's .86.
    if(actor.held==Ninja)
        r.Draw(r.ninjaHood,Basis(-side,Up,front,body),colors.body,.06f,Paint::Flat);
    else
        Oval(r,body,{1.6f,1.6f,1.6f},colors.body,.06f);
    Face(r,actor,body,side,front);
    for(float s : {-1.f,1.f})
        Foot(r,actor,side,front,s,colors.feet);

    // The hand that isn't on the prop reaches out to meet the hook.
    V3 freeHand = body-side*.779f+front*.17f-Up*.185f;
    if(actor.hooking)
        freeHand = HookHand(actor);
    else if(actor.held==Ninja) {
        // Leave the low left shoulder clear for the drawing hand.
        const float phase=std::clamp((actor.attackAge-.08f)/.085f,0.f,1.f)*
                          std::clamp((motion::BladeTime-actor.attackAge)/.18f,0.f,1.f);
        freeHand=body+side*(.78f*std::cos(PI*phase))+front*(.17f+.72f*std::sin(PI*phase))-Up*.22f;
    }
    else if(actor.held==Hammer) {
        const float travel=swinging ? std::clamp((cycle-.37f)*2.7f,0.f,1.f) : 1.f;
        freeHand=body+side*(sign*.779f*std::cos(travel*PI))+
                 front*(.14f+.66f*std::sin(travel*PI))-Up*.197f;
    }
    Oval(r,freeHand,{.368f,.337f,.394f},colors.hands,.039f);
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
            if(person && game.weapon==Hammer)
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

} // namespace tee::art
