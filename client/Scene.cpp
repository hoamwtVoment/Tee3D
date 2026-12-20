#include "Game.h"
#include "Art.h"

namespace tee {

void App::DrawScene(bool hud)
{
    using namespace art;
    r.Begin(time);
    const auto &outro=shrineOutros[0];
    const bool leaving=outro.cutIn && ShowingShrine();
    constexpr float blackout=.14f;
    if(leaving && outro.elapsed<blackout) {
        DrawExpansion(r,outro.cast);
        r.Rect(0,0,float(r.width),float(r.height),.009f,0,.004f,outro.elapsed/blackout);
        r.FlushUI();
        return;
    }
    if(shrine.Active() && ShowingShrine() && DrawExpansion(r,shrine)) {
        r.FlushUI();
        return;
    }
    // F7 is a reverse shot only. Frame elevated gates as they rise, but
    // leave the aim ray, player heading and normal play cameras alone.
    const auto &gate=shrine.Active() ? shrine : outro.cast;
    const V3 forward=r.cameraForward,up=r.cameraUp;
    const float fov=r.fovDegrees;
    bool framed=false;
    if(frontView && !spectator && !firstPerson && gate.Active() && gate.platformY>gate.origin.y+2 &&
       LenSq(r.eye-camEye)<.001f) {
        const auto pose=gate.Pose();
        const V3 target=Normalize(pose.base+Up*5.5f-r.eye);
        const float weight=std::clamp((pose.base.y-gate.groundY+12.f)/12.f,0.f,1.f)*
            std::clamp((7.f-Len(player-gate.origin))*.25f,0.f,1.f)*
            std::clamp(2.5f*Dot(target,forward),0.f,1.f)*(shrine.Active() ? 1.f : outro.Strength());
        if(weight>0) {
            r.View(r.eye,r.eye+Lerp(forward,target,weight*.56f));
            // Fit both the near feet and the much higher ridge on DM1.
            const float wide=std::clamp(74.f+1.6f*(gate.platformY-gate.origin.y),78.f,89.f);
            r.SetFov(std::lerp(fov,std::max(fov,wide),weight));
            framed=true;
        }
    }
    auto light=[&](const Shrine &d,float power=1.f) {
        if(d.age<Shrine::Open || !d.Contains(spectator ? r.eye : player)) return;
        r.Domain(d.origin,power*std::clamp((Shrine::End-d.age)*1.9f,0.f,1.f));
    };
    for(const auto &out:shrineOutros)
        if(out.cast.Active()) light(out.cast,out.Strength());
    for(const auto &d:otherShrines) light(d);
    light(shrine);
    const bool plate=arena.id==ArenaId::Baseplate;
    if(!arena.shards.empty()) r.CutTerrain(arena.shards);
    r.DrawBackdrop(plate);
    if(!plate) DrawLandscape(r,*this);
    if(!arena.shards.empty()) {
        r.CutTerrain({});
        r.DrawShards(arena.shards,plate);
    }
    if(plate) r.Mark(Decal::Spawn,{0,.004f,0},{4.1f,0,0},{0,0,-4.1f},Color::Hex(0xe0e7f3,.88f));
    r.Domain();
    for(const auto &out:shrineOutros)
        if(out.cast.Active()) DrawShrine(r,out.cast,false,out.Progress());
    for(const auto &d:otherShrines) DrawShrine(r,d);
    if(shrine.Active()) DrawShrine(r,shrine);
    DrawShadows(r,*this);
    DrawPickups(r,*this);

    for(const Bot &bot : bots) {
        if(!bot.alive) continue;
        const float opacity=PeerOpacity(bot);
        if(opacity<.02f) continue;
        r.ActorOpacity(opacity);
        Actor target{};
        target.at = bot.pos;
        target.velocity = bot.velocity;
        target.airborne = !arena.Grounded(bot.pos);
        target.jumpSpent = !bot.doubleJump;
        target.heading = bot.yaw;
        target.look = {std::sin(bot.yaw)*std::cos(bot.pitch),std::sin(bot.pitch),-std::cos(bot.yaw)*std::cos(bot.pitch)};
        target.attackAge=bot.attackAge;
        target.hammerFromLeft=bot.hammerFromLeft;
        target.phase=bot.stride;
        target.hooking=bot.hooking;
        target.hookPoint=bot.hookPoint;
        // This is free-for-all: a seat index isn't a team.
        target.held = bot.weapon;
        for(const auto &d:otherShrines)
            if(bot.peerId==d.peerId && d.age<Shrine::Open) target.seal=d.age;
        target.hurt = bot.hitFlash/.15f;
        target.spawn = bot.spawnFlash/.4f;
        target.clock = time;
        DrawActor(r,target);
        if(target.hooking) DrawHook(r,target);
        r.ActorOpacity(1);
    }

    Actor local{};
    local.at = player;
    local.look = WorldAim();
    local.velocity = velocity;
    local.heading = yaw;
    local.phase = stride;
    local.attackAge = attackAge;
    local.hurt = hurtFlash/.18f;
    local.clock = time;
    local.held = Weapon(weapon);
    if(shrine.age<Shrine::Open) local.seal=shrine.age;
    local.hammerFromLeft = hammerFromLeft;
    local.airborne = !grounded;
    local.jumpSpent = !doubleJump;
    local.hooking = hook.Visible();
    local.hookPoint = hook.point;
    local.firstPerson = firstPerson;
    if(!spectator && !firstPerson && respawn<=0 && bodyOpacity>.01f) {
        if(LenSq(camEye-r.eye)<.0001f) {
            r.ActorOpacity(bodyOpacity);
        }
        DrawActor(r,local);
        r.ActorOpacity(1);
    }
    const bool observed=spectator && followFirst && following>=0 && following<int(bots.size())
        && bots[following].alive;
    if(observed) {
        const auto &b=bots[following];
        local.at=b.pos;
        local.heading=b.yaw;
        local.look=aimDir;
        local.velocity=b.velocity;
        local.phase=b.stride;
        local.attackAge=b.attackAge;
        local.hammerFromLeft=b.hammerFromLeft;
        local.held=b.weapon;
        for(const auto &d:otherShrines)
            if(b.peerId==d.peerId && d.age<Shrine::Open) local.seal=d.age;
        local.hooking=b.hooking;
        local.hookPoint=b.hookPoint;
        local.firstPerson=true;
        DrawHook(r,local);
    }
    if(!spectator && respawn<=0) DrawHook(r,local);
    DrawEffects(r,*this);
    for(const auto &d:otherShrines) DrawSlashes(r,*this,d);
    if(shrine.Active()) DrawSlashes(r,*this,shrine);
    if(observed || (!spectator && firstPerson && respawn<=0)) {
        // Draw the same solid props in eye space without clipping them into
        // the floor or a target when the player walks up close.
        r.ClearDepth();
        DrawActor(r,local);
    }

    if(leaving && outro.elapsed<blackout+.26f)
        r.Rect(0,0,float(r.width),float(r.height),.009f,0,.004f,1-(outro.elapsed-blackout)/.26f);
    if(hud && !paused) {
        if(!console.open && !scoreboard && !emotes.open) DrawNameplates();
        DrawHUD();
        DrawVote();
        if(!console.open && !scoreboard) emotes.Draw(r,*this);
        if(!console.open && !scoreboard) chat.Draw(r);
    }
    if(profile.open) profile.Draw(*this);
    else if(console.open) console.Draw(*this);
    else if(paused) DrawPause();
    r.FlushUI();
    if(framed) {
        r.View(r.eye,r.eye+forward,up);
        r.SetFov(fov);
    }
}

} // namespace tee
