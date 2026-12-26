#include "Game.h"
#include "Art.h"
#include "Visibility.h"

namespace tee {

// Keep the title shot independent of gameplay FOV, spectating and position.
// Use the real player model and map without advancing the suspended match.
void StartMenu::DrawBackground(App &app) const
{
    using namespace art;
    auto &r=app.r;
    const float scale=std::min(r.width/1160.f,r.height/720.f);
    const float clock=float(GetTickCount64()%60000)/1000.f;
    const float fov=r.fovDegrees;
    const V3 eye=r.eye,look=r.cameraForward,up=r.cameraUp;
    const V3 feet=app.arena.spawn;
    const V3 focus=feet+V3{-1.28f,1.02f,0};
    const float distance=3.95f*r.height/std::max(1.f,720*scale);
    r.View(focus+Normalize(V3{0,.19f,1})*distance,focus);
    r.SetFov(48);
    r.Begin(clock);
    const bool plate=app.arena.id==ArenaId::Baseplate;
    r.DrawBackdrop(plate);
    if(!plate) DrawLandscape(r,app);
    if(AtHome() && !app.profile.open && !app.console.open) {
        Actor actor{};
        actor.at=feet;
        actor.heading=PI+.56f+.08f*std::sin(clock*PI*.2f);
        actor.look=Normalize(V3{std::sin(actor.heading),.065f,-std::cos(actor.heading)});
        actor.held=Gun;
        actor.clock=clock;
        r.Shadow(feet,1.17f,.83f,.52f);
        DrawActor(r,actor);
    }
    r.SetFov(fov);
    r.View(eye,eye+look,up);
}

void App::DrawScene(bool hud)
{
    if(credits) {
        credits->Draw(r);
        return;
    }
    if(start.Active()) {
        start.DrawBackground(*this);
        if(profile.open) profile.Draw(*this);
        else if(console.open) console.Draw(*this);
        else DrawPause();
        r.FlushUI();
        return;
    }
    using namespace art;
    r.Begin(time);
    const bool plate=arena.id==ArenaId::Baseplate;
    r.DrawBackdrop(plate);
    if(plate) r.Mark(Decal::Spawn,{0,.004f,0},{4.1f,0,0},{0,0,-4.1f},Color::Hex(0xe0e7f3,.88f));
    else DrawLandscape(r,*this);
    DrawShadows(r,*this);
    DrawPickups(r,*this);

    const Visibility view(r);
    for(const Bot &bot : bots) {
        if(!bot.alive) continue;
        // A hook may cross the screen even when its owner is behind us.
        const bool showBody=view.Contains(bot.pos+BodyOffset,3.5f);
        if(!showBody && !bot.hooking) continue;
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
        if(bot.weapon==Ninja && bot.attackAge<Simulation::NinjaState::Dash)
            target.dashDirection=Normalize(bot.velocity);
        target.hammerFromLeft=bot.hammerFromLeft;
        target.phase=bot.stride;
        target.hooking=bot.hooking;
        target.hookPoint=bot.hookPoint;
        // This is free-for-all: a seat index isn't a team.
        target.held = bot.weapon;
        target.hurt = bot.hitFlash/.15f;
        target.spawn = bot.spawnFlash/.4f;
        target.clock = time;
        if(showBody) DrawActor(r,target);
        if(target.hooking) DrawHook(r,target);
        r.ActorOpacity(1);
    }

    Actor local{};
    local.at = player;
    local.look = WorldAim();
    local.dashDirection=ninja.direction;
    local.velocity = velocity;
    local.heading = yaw;
    local.phase = stride;
    local.attackAge = attackAge;
    local.hurt = hurtFlash/.18f;
    local.clock = time;
    local.held = Weapon(weapon);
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
        local.hooking=b.hooking;
        local.hookPoint=b.hookPoint;
        local.firstPerson=true;
        DrawHook(r,local);
    }
    if(!spectator && respawn<=0) DrawHook(r,local);
    DrawEffects(r,*this);
    if(observed || (!spectator && firstPerson && respawn<=0)) {
        // Draw the same solid props in eye space without clipping them into
        // the floor or a target when the player walks up close.
        r.ClearDepth();
        DrawActor(r,local);
    }

    if(hud && !paused) {
        if(!console.open && !scoreboard && !emotes.open) DrawNameplates();
        DrawHUD();
        DrawVote();
        if(!console.open && !scoreboard) emotes.Draw(r,*this);
        if(!console.open && !scoreboard) chat.Draw(r,spectator,messageTime>0 && !emotes.open);
    }
    if(profile.open) profile.Draw(*this);
    else if(console.open) console.Draw(*this);
    else if(paused) DrawPause();
    r.FlushUI();
}

} // namespace tee
