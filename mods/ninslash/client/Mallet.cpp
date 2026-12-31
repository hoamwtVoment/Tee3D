#include "Art.h"
#include "Motion.h"

namespace ninslash::art {

void DrawMallet(Renderer &r, const Actor &actor, V3 center, Color hand)
{
    const bool fp=actor.firstPerson;
    const V3 forward=fp ? r.cameraForward : V3{std::sin(actor.heading),0,-std::cos(actor.heading)};
    const V3 right=(fp ? r.cameraRight : Cross(forward,Up))*(actor.hammerFromLeft ? 1.f : -1.f);
    const V3 up=fp ? r.cameraUp : Up;
    auto orient = [&](V3 p) { return right*p.x+up*p.y+forward*p.z; };
    auto sample = [&](float age) { return motion::SampleHammer(age,actor.look.y,fp); };
    const auto pose=sample(actor.attackAge);
    const V3 head=center+orient(pose.Head());
    const V3 tail=center+orient(pose.Tail());
    const V3 palm=center+orient(pose.palm);
    const float s=pose.size;

    // Trace opposing points on the trailing circular rim. Offsetting along
    // the head's axis would collapse both trails onto the same line now that
    // its axis is tangent to the sweep.
    if(actor.attackAge>.064f && actor.attackAge<.218f) {
        const float strength=std::clamp((actor.attackAge-.064f)*28,0.f,1.f)*
                             std::clamp((.218f-actor.attackAge)*22,0.f,1.f);
        auto rim = [&](const motion::HammerPose &p,float edge) {
            const V3 back=p.Head()-p.across*(s*motion::HammerPose::HeadLength*.5f);
            const V3 radial=p.axis*.6f+Cross(p.axis,p.across)*.8f;
            return center+orient(back+radial*(s*edge));
        };
        auto previous=pose;
        for(int i=1;i<=12;++i) {
            const float fraction=float(i)/12.f;
            const auto earlier=sample(actor.attackAge-fraction*.046f);
            for(float edge : {-.255f,.255f}) {
                const V3 from=rim(previous,edge);
                const V3 to=rim(earlier,edge);
                const V3 tangent=to-from;
                const V3 normal=Normalize(Cross(r.cameraForward,tangent));
                const float w=(1-fraction)*.108f*s*strength;
                if(w>.0001f && LenSq(normal)>.1f)
                    r.Mark(Decal::Shadow,(from+to)*.5f,tangent*1.4f,normal*w,
                           Color::Hex(0xfff4bd,(1-fraction)*.86f*strength),.52f);
            }
            previous=earlier;
        }
    }

    if(actor.held!=Hammer) {
        const V3 shaft=orient(pose.axis);
        const float size=actor.held==Claw ? .68f : 1.16f;
        DrawWeaponModel(r,actor.held,palm+shaft*(s*size*.597f),shaft,orient(pose.across),s*size);
        DrawHand(r,actor,palm,hand,s);
        return;
    }

    Rod(r,tail,head,s*.156f,Color::Hex(0x99612c),s*.029f,Paint::Handle);
    // Lock the grain to the handle instead of rolling around world up.
    const V3 face=orient(pose.across), shaft=orient(pose.axis);
    const M4 wood=Basis(shaft*(.685f*s),Cross(face,shaft)*(.685f*s),
                        face*(motion::HammerPose::HeadLength*s),head);
    r.Draw(r.drum,wood,Color::Hex(0xb87b38),s*.04f,Paint::Bark);
    DrawHand(r,actor,palm,hand,s);
}

} // namespace ninslash::art
