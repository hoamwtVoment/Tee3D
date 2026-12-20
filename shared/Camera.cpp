#include "Simulation.h"

namespace tee {
namespace {

constexpr V3 EyeLift{0, .13f, 0};
constexpr float MinPitch = -PI/2;
constexpr float MaxPitch = PI/2;
constexpr float Clearance = .23f;

// At the poles the world ray passes through the player rather than a
// point in front of their toes. Change framing, not the requested zoom.
float Rise(float boom)
{
    return std::min(boom*.217f,1.46f);
}

float Smooth(float t)
{
    t=std::clamp(t,0.f,1.f);
    return t*t*(3-2*t);
}

float FloorBoom(float boom,float angle)
{
    if(angle<=0) return boom;
    return std::max(0.f,std::min(boom,std::max(6.75f,boom)*(1-.45f*angle-.19f*angle*angle)));
}

float Arm(float boom,float angle,float height)
{
    const float available=std::max(0.f,height-Clearance);
    const float close=Smooth((angle-.84f)/.6f);
    const float floorLimit=std::lerp(available,std::max(.14f,available-.72f),close);
    return std::min(boom,std::max(floorLimit,FloorBoom(boom,angle)));
}

float Shoulder(float distance,float angle)
{
    const float lift=Rise(FloorBoom(distance,angle));
    // Keep contact-range targets centred until the reticle would point
    // below a touching body. Beyond that, aim smoothly towards our feet.
    const float start=angle<0 ? 1.04f : .95f;
    return lift*Smooth((MaxPitch-std::abs(angle))/(MaxPitch-start));
}

float OrbitRadius(float distance,bool side)
{
    return side ? std::max(4.65f,.78f*distance) : distance;
}

// Define the shoulder ray by its intersection with the nearest possible
// opponent centre, not two independent offsets that can miss that sphere.
// The intersection sweeps from pole to pole as pitch changes. This is
// purely camera geometry: it never reads target positions or hit results.
constexpr float ShoulderYaw=.78f;
struct Framing { float side,lift; };
Framing Frame(float radius,float angle,bool side)
{
    if(!side) return {0,Shoulder(radius,angle)};
    constexpr float reach=2*Simulation::BodyRadius;
    const float horizontal=std::max(0.f,std::cos(angle));
    const float elevation=angle+.55f*horizontal;
    const float flat=reach*std::max(0.f,std::cos(elevation));
    return {flat*std::sin(ShoulderYaw),
            reach*std::sin(elevation)*horizontal-flat*std::cos(ShoulderYaw)*std::sin(angle)};
}

// Entry distance on a normalized ray. A ray already inside a body hits it
// immediately, which is important for short moves at point-blank range.
float SphereEntry(V3 from, V3 dir, V3 center, float radius)
{
    const V3 delta = center - from;
    const float along = Dot(delta, dir);
    const float chordSq = radius * radius - LenSq(delta - dir * along);
    if(chordSq < 0)
        return -1;
    const float halfChord = std::sqrt(chordSq);
    return along + halfChord < 0 ? -1.0f : std::max(0.f, along - halfChord);
}

} // namespace

V3 Simulation::Forward() const
{
    const float horizontal = std::max(0.f,std::cos(pitch));
    return {std::sin(yaw) * horizontal, std::sin(pitch), -std::cos(yaw) * horizontal};
}

V3 Simulation::Right() const
{
    return {std::cos(yaw), 0, std::sin(yaw)};
}

V3 Simulation::CameraUp() const
{
    // The front camera looks back, so its screen right is the opposite
    // of the player's. Use yaw (not world-up) to remain stable at the poles.
    const V3 right=frontView && !firstPerson && !spectator ? -Right() : Right();
    return Normalize(Cross(right,aimDir));
}

Simulation::Contact Simulation::Trace(V3 origin, V3 dir, float limit) const
{
    Contact result{limit};
    result.floor=arena.Cast(origin,dir,result.distance,result.normal);
    for(int i = 0; i < int(bots.size()); ++i)
    {
        if(!bots[i].alive)
            continue;
        const float distance = SphereEntry(origin, dir, bots[i].pos + BodyOffset, BodyRadius);
        if(distance >= 0 && distance <= result.distance)
            result = {distance, i, false};
    }
    return result;
}

float Simulation::CameraRise() const
{
    // At a 56 degree vertical FOV this projects the player center to 70% of
    // the frame. Limit the offset at long zooms to preserve close targeting.
    return Frame(OrbitRadius(cameraDistance,shoulderView),pitch,shoulderView).lift;
}

void Simulation::ChangeView(bool toFirstPerson, float distance)
{
    Reframe(toFirstPerson ? 1 : firstPerson ? 0 : ViewMode(),distance);
}

void Simulation::SetViewMode(int mode)
{
    if(mode<0 || mode>3 || mode==ViewMode()) return;
    Reframe(mode,cameraDistance);
}

void Simulation::Reframe(int mode,float distance)
{
    // Preserve the target only on an explicit view/zoom change. Normal
    // camera updates must never rotate when a moving target crosses it.
    SyncCamera();
    const bool wasSide=shoulderView;
    firstPerson=mode==1;
    shoulderView=mode==2;
    frontView=mode==3;
    cameraDistance=distance;
    if(spectator) return;
    const V3 delta = aimPoint - player - BodyOffset - (firstPerson ? EyeLift : V3{});
    const float flat=std::hypot(delta.x,delta.z);
    const float radius=OrbitRadius(distance,shoulderView);
    // Limit yaw when terrain is closer than a touching player. For players
    // the actual camera offset always fits, including near the poles.
    const float maxSide=flat*std::sin(ShoulderYaw);
    pitch = std::atan2(delta.y,flat);
    if(!firstPerson) {
        const float aboveFloor=player.y+BodyOffset.y-arena.SurfaceBelow(player);
        float low=MinPitch, high=MaxPitch;
        for(int j=0;j<22;++j) {
            const float mid=(low+high)*.5f;
            const auto frame=Frame(radius,mid,shoulderView);
            const float x=std::min(frame.side,maxSide);
            const float forward=std::sqrt(flat*flat-x*x);
            const float height=delta.y*std::cos(mid)-forward*std::sin(mid);
            // SyncCamera lifts the eye at ground contact. Only the part
            // perpendicular to the optical axis changes the target ray.
            const float eyeHeight=aboveFloor+frame.lift*std::cos(mid)-Arm(radius,mid,aboveFloor)*std::sin(mid);
            const float lift=shoulderView ? frame.lift :
                frame.lift+std::max(0.f,Clearance-eyeHeight)*std::cos(mid);
            if(height>lift) low=mid;
            else high=mid;
        }
        pitch=(low+high)*.5f;
    }
    if((wasSide || shoulderView) && flat>.001f) {
        const float x=std::min(Frame(radius,pitch,shoulderView).side,maxSide);
        const float heading=std::atan2(delta.x,-delta.z)-std::asin(x/flat);
        yaw=std::remainder(yaw+std::clamp(std::remainder(heading-yaw,2*PI),-ShoulderYaw,ShoulderYaw),2*PI);
    }
    SyncCamera();
}

void Simulation::SyncCamera()
{
    const V3 center = player + BodyOffset;
    pitch=std::clamp(pitch,MinPitch,MaxPitch);
    aimDir=Forward();
    if(spectator) {
        camEye=spectatorEye;
        camTarget=aimPoint=camEye+aimDir*10;
        return;
    }
    const V3 up = Cross(Right(), aimDir);
    const float orbit=OrbitRadius(cameraDistance,shoulderView);
    const float boom=firstPerson ? 0.f : orbit;
    const auto frame=Frame(orbit,pitch,shoulderView);
    const V3 offset=firstPerson ? EyeLift : up*frame.lift+Right()*frame.side;
    V3 normal{};
    V3 pivot=center+offset;
    float pivotReach=Len(offset);
    if(!firstPerson && !arena.solids.empty() && arena.Cast(center,Normalize(offset),pivotReach,normal,.24f))
        pivot=center+Normalize(offset)*pivotReach;

    // Anticipate the floor instead of hitting a hard pitch stop. Compress
    // the arm before reaching the horizon of the ground-level orbit.
    float arm=boom;
    float floor=0;
    if(!firstPerson) {
        floor=arena.SurfaceBelow(player);
        arm=Arm(boom,pitch,center.y-floor);
        // In shoulder view an upward translation would also change the
        // bearing to a close target. Slide along the optical axis instead.
        if(shoulderView && aimDir.y>0)
            arm=std::min(arm,std::max(0.f,pivot.y-floor-Clearance)/aimDir.y);
    }
    camEye=pivot-aimDir*arm;
    if(!firstPerson) {
        // Only terrain shortens the arm. Players obstructing the view are
        // faded in the render pass and cannot push or steer the camera.
        camEye.y=std::max(camEye.y,floor+Clearance);
        if(!arena.solids.empty()) {
            // Trace back from the pivot and then check sight of the actual
            // player. A low ceiling or an inside corner can block either.
            for(const V3 start:{pivot,center}) {
                const V3 dir=Normalize(camEye-start);
                float span=Len(camEye-start);
                if(arena.Cast(start,dir,span,normal,.18f)) {
                    camEye=start+dir*std::max(0.f,span-.025f);
                }
            }
        }
    }

    // Trace along the fixed optical axis at the player's depth. This also
    // handles terrain clipping where the eye is no longer on the ideal boom.
    const V3 origin=camEye+aimDir*std::max(0.f,Dot(pivot-camEye,aimDir));
    const Contact hit=Trace(origin,aimDir,160);
    const float distance=hit.bot>=0
        ? std::max(0.f,Dot(bots[hit.bot].pos+BodyOffset-origin,aimDir))
        : hit.distance;
    aimPoint=origin+aimDir*distance;

    // A reverse shot changes only composition, not the simulation ray.
    if(frontView && !firstPerson) {
        const float radius=cameraDistance*.81f;
        const float bottom=floor+Clearance-center.y;
        const float lift=std::max(bottom,radius*std::sin(pitch+.24f*std::cos(pitch)));
        const float reach=std::sqrt(std::max(0.f,radius*radius-lift*lift));
        const V3 out=Normalize(V3{reach*std::sin(yaw),lift,-reach*std::cos(yaw)});
        float length=radius;
        if(arena.Cast(center,out,length,normal,.18f)) length=std::max(.01f,length-.025f);
        camEye=center+out*length;
        camTarget=center;
        aimDir=-out;
        bodyOpacity=Smooth((length-1.3f)/1.6f);
        return;
    }
    camTarget = camEye + aimDir * 10;
    // Keep feet, hook and shadow anchored to the same physical coordinates.
    // Fade the actual model instead of moving it to an artificial depth.
    const V3 relative=center-camEye;
    const float depth=Dot(relative,aimDir);
    // A floor or wall may push the eye away from the normal orbit. Fade
    // before the feet are cropped, using the actual view after collision.
    const float margin=depth*std::tan(28*PI/180)-std::abs(Dot(relative,Cross(Right(),aimDir)));
    bodyOpacity=firstPerson ? 1.f : Smooth(std::min((depth-1.48f)/3.14f,margin/1.4f));
    // Looking down puts the local tee between the reticle and the ground.
    // Reveal the target instead of pulling the camera through the body.
    if(!firstPerson && pitch<0) {
        const float axisGap=Len(relative-aimDir*depth);
        bodyOpacity*=Smooth(axisGap/BodyRadius);
    }
}

V3 Simulation::WorldAim() const
{
    const V3 direction = Normalize(aimPoint - player - BodyOffset);
    return LenSq(direction) > 0 ? direction : Forward();
}

V3 Simulation::Muzzle() const
{
    // The eye-space prop is smaller and closer to the screen center. Match
    // its front so a beam never appears to emerge from the screen edge.
    const V3 right = Right();
    V3 point = firstPerson
        ? camEye + aimDir * 1.10f + right * .25f - Cross(right, aimDir) * .145f
        : player + BodyOffset + right * .82f + WorldAim() * 1.10f - V3{0, .1f, 0};
    const float vertical=Smooth((std::abs(WorldAim().y)-.76f)/.24f);
    point=Lerp(point,player+BodyOffset+WorldAim()*.64f,vertical);
    point.y = std::max(.12f, point.y);
    if(!arena.solids.empty()) {
        const V3 center=player+BodyOffset,dir=Normalize(point-center);
        float distance=Len(point-center);
        V3 normal{};
        if(arena.Cast(center,dir,distance,normal))
            point=center+dir*std::max(0.f,distance-.08f);
    }
    return point;
}

void Simulation::ReadControls()
{
    const auto& pressed = inputFrame.keysPressed;
    scoreboard = inputFrame.keysDown[VK_TAB];
    const bool zoomWheel=inputFrame.keysDown[VK_CONTROL];
    wheelRemainder += inputFrame.wheel;
    const int notches = wheelRemainder / WHEEL_DELTA;
    wheelRemainder %= WHEEL_DELTA;
    const int zoomIn = pressed[VK_OEM_PLUS] || pressed[VK_ADD];
    const int zoomOut = pressed[VK_OEM_MINUS] || pressed[VK_SUBTRACT];
    const int zoom=zoomOut-zoomIn-(zoomWheel ? notches : 0);
    const float distance = std::clamp(cameraDistance + zoom*.65f, 4.65f, 11.f);
    if(!spectator) {
        if(pressed[VK_F5]) SetViewMode(firstPerson ? 0 : 1);
        else if(pressed[VK_F6]) SetViewMode(shoulderView ? 0 : 2);
        else if(pressed[VK_F7]) SetViewMode(frontView ? 0 : 3);
        if(distance!=cameraDistance) ChangeView(firstPerson,distance);
    }

    // There is one authoritative orientation. Strafing only uses the right
    // vector; neither keyboard input nor velocity is allowed to write yaw.
    yaw = std::remainder(yaw + inputFrame.mouseDx * sensitivity, 2 * PI);
    pitch = std::clamp(pitch - inputFrame.mouseDy * sensitivity, MinPitch, MaxPitch);
    if(spectator) return;

    for(int i = 0; i < WeaponCount; ++i)
        if(pressed['1' + i])
            Select(i);
    const int steps = (zoomWheel ? 0 : notches) + int(inputFrame.mousePressed[2]);
    if(steps) {
        int next=weapon;
        for(int i=0;i<std::abs(steps);++i) {
            do { next=(next+(steps>0 ? 1 : -1)+WeaponCount)%WeaponCount; }
            while(!Owns(next));
        }
        Select(next);
    }
}

} // namespace tee
