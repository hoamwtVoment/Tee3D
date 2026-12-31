#include "Game.h"
#include "Art.h"

namespace ninslash {

// The preview is the final pass. Use the world meshes with a dedicated
// square viewport and lens, independent of gameplay FOV and camera mode.
void Renderer::PreviewOutfit(const Menu &menu, const module::Pack &pockets)
{
    const auto oldView=view,oldProj=proj;
    const V3 oldEye=eye,oldRight=cameraRight,oldUp=cameraUp,oldForward=cameraForward;
    D3D11_VIEWPORT previous{};
    UINT count=1;
    ctx->RSGetViewports(&count,&previous);
    const D3D11_VIEWPORT square{menu.previewX,menu.previewY,menu.previewSize,menu.previewSize,0,1};
    ctx->RSSetViewports(1,&square);
    ctx->VSSetShader(vs.Get(),nullptr,0);
    ctx->OMSetDepthStencilState(depthOn.Get(),0);
    ctx->OMSetBlendState(nullptr,nullptr,0xffffffff);
    ClearDepth();
    proj=Perspective(34*PI/180,1,.055f,40);
    View({0,1.27f,-4.6f},{0,1.15f,0});
    art::Actor actor{};
    actor.preview=true;
    actor.heading=menu.angle;
    actor.outfit=menu.draft;
    if(menu.page==Menu::Wardrobe) Shadow({0,0,0},1,.6f,.48f);
    if(menu.page==Menu::Armory || menu.page==Menu::Backpack) {
        const float a=menu.angle;
        const int id=menu.page==Menu::Backpack ? module::Recipe(menu.frame,menu.tip) : menu.weapon;
        art::DrawWeaponModel(*this,Weapon(id),{0,1.12f,0},{-std::cos(a),0,std::sin(a)},art::Up,1.06f);
    } else art::DrawActor(*this,actor);
    if(menu.page==Menu::Backpack) {
        // Small non-overlapping viewports reuse the exact assembled meshes.
        const float unit=menu.previewSize/312;
        for(int i=0;i<int(pockets.size());i++) {
            if(!pockets[i]) continue;
            const D3D11_VIEWPORT icon{menu.previewX+(100+i*176)*unit,menu.previewY-106*unit,
                                      48*unit,48*unit,0,1};
            ctx->RSSetViewports(1,&icon);
            art::DrawWeaponModel(*this,Weapon(pockets[i]),{0,1.15f,0},{-1,.19f,.17f},art::Up,1.12f);
        }
    }
    ctx->RSSetViewports(1,&previous);
    view=oldView; proj=oldProj; eye=oldEye;
    cameraRight=oldRight; cameraUp=oldUp; cameraForward=oldForward;
}

void App::DrawHome()
{
    using namespace art;
    const auto view=r.view, proj=r.proj;
    const V3 eye=r.eye,right=r.cameraRight,up=r.cameraUp,forward=r.cameraForward;
    const float aspect=float(r.width)/r.height;
    const float distance=std::max(1.f,1.55f/aspect);
    r.Begin(homeTime);
    if(menu.page==Menu::Start) {
        // Preview a fresh map without touching a suspended match.
        static Simulation preview;
        if(preview.pickups.empty() || preview.arena.id!=startMap) preview.InitWorld(startMap);
        const bool plate=startMap==ArenaId::Baseplate;
        const V3 target=plate ? V3{0,1,-5} : V3{0,Generated(startMap) ? 7.f : 15.f,0};
        r.View(target+(plate ? V3{8,6,13} : Generated(startMap) ? V3{38,56,88} : V3{47,39,75})*distance,target);
        r.proj=Perspective(49*PI/180,aspect,.055f,650);
        r.proj.m[2][0]=.36f;
        r.DrawBackdrop(plate);
        DrawLandscape(r,preview);
        DrawDevices(r,preview.arena,homeTime);
        DrawPickups(r,preview);
        if(trainingBots) for(size_t i=0;i<preview.bots.size();++i) {
            Actor a{};
            a.at=preview.bots[i].pos;
            a.heading=preview.bots[i].yaw;
            a.look={std::sin(a.heading),0,-std::cos(a.heading)};
            a.outfit=botOutfits[i%botOutfits.size()];
            a.clock=homeTime;
            DrawActor(r,a);
        }
    } else {
        r.View({0,1.55f,5.f*distance},{0,1.f,0});
        r.proj=Perspective(40*PI/180,aspect,.055f,650);
        r.proj.m[2][0]=.4f;
        r.DrawBackdrop(false);
        DrawTitleIsland(r);
        Actor hero{};
        hero.outfit=outfit;
        hero.heading=PI+.46f+.1f*std::sin(homeTime);
        hero.look={std::sin(hero.heading),.04f,-std::cos(hero.heading)};
        hero.clock=homeTime;
        hero.held=Weapon(weapon);
        r.Shadow({0,.01f,0},1,.7f,.45f);
        DrawActor(r,hero);
    }
    if(profile.open) profile.Draw(*this);
    else DrawPause();
    r.FlushUI();
    if(!profile.open && (menu.page==Menu::Wardrobe || menu.page==Menu::Armory ||
       (menu.page==Menu::Backpack && !menu.stock))) r.PreviewOutfit(menu,blueprints);
    r.view=view; r.proj=proj; r.eye=eye;
    r.cameraRight=right; r.cameraUp=up; r.cameraForward=forward;
}

void App::DrawScene(bool hud)
{
    using namespace art;
    if(home) { DrawHome(); return; }
    r.Begin(time);
    const bool plate=arena.id==ArenaId::Baseplate;
    r.DrawBackdrop(plate);
    if(plate) r.Mark(Decal::Spawn,{0,.004f,0},{4.1f,0,0},{0,0,-4.1f},Color::Hex(0xe0e7f3,.88f));
    else DrawLandscape(r,*this);
    DrawDevices(r,arena,time);
    DrawShadows(r,*this);
    DrawPickups(r,*this);

    for(const Bot &bot : bots) {
        if(!bot.alive) continue;
        const float opacity=PeerOpacity(bot);
        if(opacity<.02f) continue;
        r.ActorOpacity(opacity);
        Actor target{};
        target.outfit=BotOutfit(size_t(&bot-bots.data()));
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
        target.hurt = bot.hitFlash/.15f;
        target.spawn = bot.spawnFlash/.4f;
        target.clock = time;
        DrawActor(r,target);
        if(target.hooking) DrawHook(r,target);
        r.ActorOpacity(1);
    }

    Actor local{};
    local.outfit=outfit;
    local.at = player;
    local.look = WorldAim();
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
        local.outfit=BotOutfit(following);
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
        if(!console.open && !scoreboard) chat.Draw(r);
    }
    if(profile.open) profile.Draw(*this);
    else if(console.open) console.Draw(*this);
    else if(paused) DrawPause();
    r.FlushUI();
    if(paused && !profile.open && !console.open && (menu.page==Menu::Wardrobe || menu.page==Menu::Armory ||
       (menu.page==Menu::Backpack && !menu.stock)))
        r.PreviewOutfit(menu,blueprints);
}

} // namespace ninslash
