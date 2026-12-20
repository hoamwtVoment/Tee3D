#include "Simulation.h"

namespace tee {
namespace {

// The map uses axis-aligned ledges, but the building can have any yaw.
// Test both pairs of horizontal axes: sampling just its centre or its four
// corners misses narrow shelves that slice through a side of the building.
bool Overlaps(const Terrain &box,const ShrinePose &pose,float width,float depth)
{
    const V3 offset=(box.low+box.high)*.5f-pose.base;
    const V3 half=(box.high-box.low)*.5f;
    const float c=std::abs(pose.x.x),s=std::abs(pose.x.z);
    return std::abs(offset.x)<half.x+width*c+depth*s &&
           std::abs(offset.z)<half.z+width*s+depth*c &&
           std::abs(Dot(offset,pose.x))<width+half.x*c+half.z*s &&
           std::abs(Dot(offset,pose.z))<depth+half.x*s+half.z*c;
}

Shrine PlaceShrine(const Arena &arena,V3 origin,float yaw)
{
    // Keep the spell centred on the caster. Only the gate may turn around
    // that centre, and only when its preferred position has poor clearance.
    const float floor=arena.SurfaceBelow(origin);
    Shrine best{origin,yaw,0};
    float bestCost=1.e9f;
    for(int i=0;i<72;++i) {
        const float turn=((i+1)/2)*(PI/36.f);
        const float cost=7*turn;
        if(cost>=bestCost) break;
        Shrine site{origin,yaw+(i%2 ? turn : -turn),0};
        const auto pose=site.Pose();
        if(std::abs(pose.base.x)>arena.halfWidth || std::abs(pose.base.z)>arena.halfDepth)
            continue;

        // Clearance includes the eaves, raised ridge and forward horns.
        // A low wall can lift the roof into another shelf. Repeat until
        // there is a full building-height gap, independent of solid order.
        site.platformY=floor;
        float previous;
        do {
            previous=site.platformY;
            for(const auto &box:arena.solids) {
                if(box.high.y<=site.platformY || box.low.y>=site.platformY+12.4f) continue;
                if(Overlaps(box,pose,10.f,6.5f)) site.platformY=box.high.y;
            }
        } while(site.platformY>previous);

        // The steps clear the entire bank, but the masonry underneath
        // must reach solid ground at the centre. A higher ledge touching
        // just one corner would leave the rest of the pier in midair.
        for(const auto &box:arena.solids)
            if(box.high.y<=site.platformY && box.high.y>site.groundY &&
               Overlaps(box,pose,0,0))
                site.groundY=box.high.y;
        const float unsupported=site.platformY-std::max(floor,site.groundY);
        const float total=cost+site.platformY-floor+unsupported;
        if(total<bestCost) {
            best=site;
            bestCost=total;
        }
    }
    return best;
}

} // namespace

ShrinePose Shrine::Pose() const
{
    auto ease=[&](float a,float b) {
        const float u=std::clamp((age-a)/(b-a),0.f,1.f);
        return u*u*(3-2*u);
    };
    const V3 z{std::sin(yaw),0,-std::cos(yaw)};
    const float rise=ease(Emerge,Jaw+.22f)*(1-ease(End-1.15f,End));
    // Leave the regular third-person boom clear of the nearest skulls.
    V3 base=origin-z*13.6f;
    base.y=std::lerp(groundY-12.35f,platformY,rise);
    return {base,{z.z,0,-z.x},z,ease(Jaw-.07f,Jaw+.22f),ease(Skulls-.40f,Skulls+.57f)};
}

ShrineBody::ShrineBody(const Shrine &shrine) : pose(shrine.Pose())
{
    // Match the local dimensions in ShrineModel. Leave the recess between
    // the teeth open and use three tiers for the curved tile roof. Decorative
    // horns and individual tiles should not snag movement or the hook.
    const float jaw=1.71f*(1-pose.open), skull=-3.15f*(1-pose.bones);
    const float floor=shrine.groundY-pose.base.y;
    parts=std::to_array<Terrain>({
        {{-6.70f,floor,-3.65f},{6.70f,.52f,3.65f}},
        {{-6.20f,.52f,-3.35f},{6.20f,.98f,3.35f}},
        {{-5.70f,.98f,-3.04f},{5.70f,1.44f,3.04f}},
        {{-5.72f,1,-3.36f},{-4.60f,7.4f,-2.24f}},
        {{ 4.60f,1,-3.36f},{ 5.72f,7.4f,-2.24f}},
        {{-5.72f,1, 2.24f},{-4.60f,7.4f, 3.36f}},
        {{ 4.60f,1, 2.24f},{ 5.72f,7.4f, 3.36f}},
        {{-5,1.37f,-2.45f},{5,7.75f,1.55f}},
        {{-4.8f,2.55f,1.55f},{-2.15f,6.7f,3.32f}},
        {{2.15f,2.55f,1.55f},{4.8f,6.7f,3.32f}},
        {{-2.45f,.5f,1.55f},{2.45f,2.64f+jaw,3.79f}},
        {{-2.45f,5.95f-jaw,1.55f},{2.45f,7.4f,3.79f}},
        {{-8.75f,7.12f,-5},{8.75f,8.2f,5}},
        {{-7.21f,8.2f,-2.81f},{7.21f,9.43f,2.81f}},
        {{-5.85f,9.43f,-1.24f},{5.85f,11.05f,1.24f}},
        {{-2,skull,3.55f},{2,skull+2.48f,5.83f}},
        {{-7.18f,skull,2.1f},{-2,skull+2.69f,4.94f}},
        {{2,skull,2.1f},{7.18f,skull+2.69f,4.94f}}
    });
    // Never let the underground portion protrude through a bridge's ceiling.
    for(auto part:parts) {
        part.low.y=std::max(floor,part.low.y);
        if(part.high.y>part.low.y) parts[count++]=part;
    }
}

void Simulation::SyncShrineBodies()
{
    arena.shrines.clear();
    auto add=[&](const Shrine &s) {
        if(s.Active() && s.age>=Shrine::Emerge) arena.shrines.emplace_back(s);
    };
    add(shrine);
    for(const auto &s:otherShrines) add(s);
    if(hook.Attached() && hook.anchor==HookLine::ShrineAnchor && !arena.OnShrine(hook.point))
        hook.Release();
}

bool Simulation::GrantShrine()
{
    if(spectator || respawn>0 || shrine.Active() || hasShrine) return false;
    hasShrine=true;
    return true;
}

void Simulation::DismantleShots(const Shrine &domain)
{
    if(domain.age<Shrine::Open || !domain.Active()) return;
    // Dismantle, not detonate: even a grenade is cut before its fuse can fire.
    std::erase_if(shots,[&](const Projectile &p) { return domain.Contains(p.pos); });
}

void Simulation::UpdateShrine(float dt)
{
    if(spectator || respawn>0 || (shrine.Active() && inputFrame.keysPressed['R'])) {
        hasShrine=false;
        shrine={};
        return;
    }
    if(!shrine.Active()) {
        if(hasShrine && inputFrame.keysPressed['R']) {
            hasShrine=false;
            shrine=PlaceShrine(arena,player,yaw);
        }
        return;
    }

    // Count crossed strike boundaries, not rendered frames. First hit on the
    // white cut, then five per second, including anyone entering mid-cast.
    auto pulses=[](float age) {
        return std::clamp(int(std::floor((age-Shrine::Open+.0005f)*5))+1,
                          0,int(Shrine::Duration*5));
    };
    const int before=pulses(shrine.age);
    shrine.age+=dt;
    if(std::abs(shrine.age-Shrine::Open)<.0005f) shrine.age=Shrine::Open;
    DismantleShots(shrine);
    for(int n=before;n<pulses(shrine.age);++n) {
        for(int i=0;i<int(bots.size());++i) {
            const Bot &b=bots[i];
            if(!b.alive || b.kicked || b.spectator || !shrine.Contains(b.pos)) continue;
            // Cleave adapts to armor and uses the same death/frag path as weapons.
            HitBot(i,2.f+std::min(2.f,b.armor),b.pos+BodyOffset);
        }
        for(auto &p:pickups) {
            if(!shrine.Contains(p.pos)) continue;
            // Refresh a short lease so cancelling a cast never hides items
            // for the remainder of a minute or cuts a normal respawn short.
            p.timer=std::max(p.timer,.5f);
            if(!p.visible) continue;
            p.visible=false;
            effects.push_back({EffectKind::Pickup,p.pos+V3{0,.78f,0}});
        }
    }
    if(!shrine.Active()) shrine={};
}

} // namespace tee
