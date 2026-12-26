#include "Art.h"

namespace tee::art {

V3 HookHand(const Actor &actor)
{
    const V3 side{std::cos(actor.heading),0,std::sin(actor.heading)};
    const V3 center = actor.at + Simulation::BodyOffset;
    const V3 toward = Normalize(actor.hookPoint-center);
    // Keep the wrist outside the body when turning away from an anchor.
    const V3 reach = Normalize(toward*.44f-side*.89f+Up*.15f);
    return center+reach*1.045f;
}

namespace {

V3 Head(Renderer &r, V3 tip, V3 axis, float size, float handedness)
{
    // A short swivel at the ferrule lets the flukes show when looking
    // along the line. Keep the point pinned to the actual contact; the
    // first link is threaded onto the other end of the articulated part.
    const V3 ray=Normalize(tip-r.eye);
    const V3 transverse=axis-ray*Dot(ray,axis);
    const float endOn=std::max(0.f,.72f-Len(transverse));
    const float floor=std::clamp(1-tip.y/.30f,0.f,1.f);
    V3 forward=axis+transverse*(endOn/std::max(.068f,Len(transverse)));
    forward.y-=floor*std::max(0.f,forward.y-axis.y);
    forward=Normalize(forward);
    const V3 across=Normalize(Cross(forward,std::abs(forward.y)<.999f ? Up : V3{0,0,1}));
    const V3 rise=Cross(across,forward);
    const float reach=size*(1+.72f*endOn);
    const float roll=.63f*handedness*(1-floor)+PI*.5f*floor;
    const V3 wing=rise*std::cos(roll)-across*std::sin(roll);
    r.Draw(r.hookTip,Basis(forward*reach,wing*size,Cross(forward,wing)*size,tip),
           {},.024f*size,Paint::Satin);
    Rod(r,tip-forward*(.305f*reach),tip-forward*(.438f*reach),
        .119f*size,Color::Hex(0x556173),.014f*size,Paint::Satin);
    return tip-forward*(.409f*reach);
}

void Chain(Renderer &r, V3 hand, V3 tip, bool firstPerson)
{
    if(LenSq(tip-hand)<.045f*.045f) return;

    // The whole line is in world space. Taper the section next to the eye
    // (especially in first person) and lengthen links seen almost end-on.
    // The resulting solids still intersect, rotate and occlude one another.
    auto depth=[&](V3 p) { return Dot(p-r.eye,r.cameraForward); };
    auto scale=[&](V3 p) { return std::clamp(depth(p)/7.15f,.08f,1.f); };
    const float distance=Len(tip-hand);

    // A fixed anchor can go behind the player. Clip the off-screen portion
    // before tessellation; otherwise a near-parallel line just behind the
    // eye can consume the entire link budget before reaching the wrist.
    float covered=0;
    auto trim=[&](float atTip, float atHand) {
        if(atTip<0)
            covered=atHand<=0 ? distance : std::max(covered,distance*(-atTip)/(atHand-atTip));
    };
    trim(depth(tip)-.12f,depth(hand)-.12f);
    for(float sign : {-1.f,1.f}) {
        auto clipSide=[&](V3 side, float projection) {
            auto boundary=[&](V3 p) {
                return depth(p)/projection+sign*Dot(p-r.eye,side)+.86f;
            };
            trim(boundary(tip),boundary(hand));
        };
        clipSide(r.cameraRight,r.proj.m[0][0]);
        clipSide(r.cameraUp,r.proj.m[1][1]);
    }
    if(covered==0) {
        const float wrist=firstPerson ? -Dot(hand-r.eye,r.cameraRight)/.318f : 1.f;
        tip=Head(r,tip,(tip-hand)/distance,std::min(scale(tip),distance*1.12f),wrist);
    }
    const float length=Len(tip-hand);
    const V3 axis=(tip-hand)/length;
    const V3 across=Normalize(Cross(axis,std::abs(axis.y)<.999f ? Up : V3{0,0,1}));
    const V3 rise=Cross(across,axis);
    const float offset=Len(Cross(axis,hand-r.eye));
    auto obliquity=[&](V3 p) { return offset/std::max(.01f,Len(p-r.eye)); };

    // Pay links out from the wrist; the first link stays on the ferrule.
    // The pitch joins the inside ends of adjacent perpendicular rings.
    constexpr float pitch=.232f;
    for(int i=0; covered<length && i<192; ++i) {
        const V3 at=tip-axis*covered;
        const float width=scale(at);
        // Take up the remainder inside the palm, not through its back.
        const float stretch=std::clamp(.63f/std::max(.1f,obliquity(at)),1.f,3.6f);
        const float along=std::min(width*stretch,(length-covered)/pitch);
        if(along<width*.20f) break;
        const V3 center=at-axis*(pitch*along*.5f);
        const float turn=.17f+.025f*covered+(i%2)*PI*.5f;
        const V3 radial=rise*std::cos(turn)-across*std::sin(turn);
        const M4 model=Basis(axis*along,radial*width,Cross(axis,radial)*width,center);
        const Color steel=Color::Hex(i%2 ? 0x626c79 : 0x959faa);
        r.Draw(r.chainLink,model,steel,.015f*width,Paint::Satin);
        covered+=pitch*along;
    }
}

V3 EyeHand(const Renderer &r, const Actor &actor)
{
    // The other hand swaps sides with the mallet, rather than having the
    // mallet obscure the wrist and the near end of the chain.
    float side=-1;
    if(actor.held==Hammer) {
        const float t=std::clamp((actor.attackAge-.09f)/.10f,0.f,1.f);
        side=std::cos(PI*t)*(actor.hammerFromLeft ? 1.f : -1.f);
    }
    return r.eye+r.cameraForward*.66f+r.cameraRight*(.318f*side)-r.cameraUp*.203f;
}

} // namespace

void DrawHook(Renderer &r, const Actor &actor)
{
    if(!actor.hooking) return;
    const V3 hand = actor.firstPerson ? EyeHand(r,actor) : HookHand(actor);
    V3 tip = actor.hookPoint;
    if(tip.y<.015f) tip.y=.015f;
    if(LenSq(tip-(actor.at+Simulation::BodyOffset))>.68f)
        Chain(r,hand,tip,actor.firstPerson);
    if(actor.firstPerson)
        Oval(r,hand,{.082f,.073f,.084f},actor.held==Ninja ? NinjaSuit.hands : Sand.hands,.007f);
}
} // namespace tee::art
