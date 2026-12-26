#include "Game.h"
#include "Localization.h"
#include "assets/AssetPack.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <string_view>

namespace tee {
namespace {
using i18n::Tr;
using i18n::Format;

constexpr float white[] = {1, 1, 1, 1};
constexpr float ink[] = {.085f, .145f, .225f, 1};
constexpr float sand[] = {.78f, .64f, .40f, 1};

struct Sight
{
    const char* cursor;
    const char* ammo;
    float ammoSize;
};

// Each projectile occupies a different fraction of its 64px sprite cell.
constexpr Sight sights[WeaponCount] = {
    {"weapon_hammer_cursor",  nullptr,                     0},
    {"weapon_gun_cursor",     "weapon_gun_projectile",     30},
    {"weapon_shotgun_cursor", "weapon_shotgun_projectile", 34},
    {"weapon_grenade_cursor", "weapon_grenade_projectile", 23},
    {"weapon_laser_cursor",   "weapon_laser_projectile",   27},
    {"weapon_hammer_cursor",  nullptr,                     0},
};

void Icon(Renderer& r, std::string_view name, float cx, float cy,
          float w, float h, const float color[4] = white)
{
    using namespace tee3d::assets;
    const Sprite* sprite = FindSprite(name);
    if(!sprite)
        return;
    const Texture& atlas = sprite->atlas == Atlas::Tee ? r.teeSkin : r.gameAtlas;
    if(!atlas.srv)
        return;
    const auto uv = Uv(*sprite, atlas.width, atlas.height);
    r.SpriteUI(atlas, cx - w * .5f, cy - h * .5f, w, h, uv[0], uv[1], uv[2], uv[3], color);
}

void Meters(App& app, float scale)
{
    const int hp = std::clamp(int(std::ceil(app.health)), 0, 10);
    const int ap = std::clamp(int(std::ceil(app.armor)), 0, 10);
    const Sight& sight = sights[app.weapon];
    const float step = std::round(30 * scale);
    const float y = std::round(27 * scale);
    constexpr float empty[] = {1, 1, 1, .83f};
    for(int i = 0; i < 10; ++i)
    {
        const float x = y + step * i;
        // Match the flat pickups in the world. Empty outlines have less
        // transparent padding, so compensate to keep the same silhouette.
        if(i < hp)
            Icon(app.r, "pickup_health", x, y, 35 * scale, 35 * scale);
        else
            Icon(app.r, "hud_health_empty", x, y, 28 * scale, 26 * scale, empty);
        if(i < ap)
            Icon(app.r, "pickup_armor", x, y + step, 35 * scale, 35 * scale);
        else
            Icon(app.r, "hud_armor_empty", x, y + step, 22 * scale, 26 * scale, empty);
        if(sight.ammo && i < app.ammo[app.weapon])
            Icon(app.r, sight.ammo, x, y + step * 2, sight.ammoSize * scale, sight.ammoSize * scale);
    }
    if(app.weapon==Ninja) {
        constexpr float gold[]={1,.76f,.27f,1},ice[]={.42f,.92f,1,1};
        const float top=y+step*2;
        const auto label="NINJA  "+std::to_string(int(std::ceil(app.ninja.remaining)))+"s";
        app.r.RoundRect(14*scale,top-14*scale,296*scale,29*scale,9*scale,ink);
        app.r.Label(23*scale,top-10*scale,18*scale,label,white);
        const float left=139*scale;
        app.r.RoundRect(left,top-7*scale,160*scale*app.ninja.remaining/Simulation::NinjaState::Duration,7*scale,3*scale,gold);
        const float ready=1-std::clamp(app.fireCooldown/Simulation::NinjaState::Delay,0.f,1.f);
        if(ready>0) app.r.RoundRect(left,top+3*scale,160*scale*ready,4*scale,2*scale,ice);
    }
    if(sight.ammo && app.ammo[app.weapon] == 0)
    {
        const float size = 24 * scale;
        Icon(app.r, sight.ammo, y, y + step * 2, size, size, empty);
        app.r.Label(y + step * .6f, y + step * 2 - size * .5f, size, "0", white, 1.5f * scale);
    }
}

// Use the default skin and a single bold silhouette even at icon scale.
void Portrait(Renderer& r, float x, float y, float d, const float color[4], bool out, bool spent)
{
    constexpr float black[] = {.09f,.08f,.11f,1};
    const float body = d * 1.56f;
    const float feet[] = {color[0] * .85f, color[1] * .79f, color[2] * .56f, 1};
    Icon(r, "tee_body_outline", x, y, body, body);
    // Draw both shoe silhouettes behind the fill so their outlines don't
    // cut across the belly. Separate the two small shapes at HUD scale.
    const float footY=y+d*.445f, shoe=d*.62f;
    for(float dx : {-.295f,.295f})
        Icon(r, "tee_feet_outline", x+dx*d, footY, shoe, shoe);
    Icon(r, "tee_body_fill", x, y, body, body, color);
    Icon(r, "tee_body_shadow", x, y, body, body);
    Icon(r, out ? "tee_eyes_pain" : "tee_eyes_normal",
         x + d * .135f, y - d * .06f, d, d * .5f);
    for(float dx : {-.295f,.295f})
        Icon(r, "tee_feet_fill", x+dx*d, footY, shoe, shoe, spent ? black : feet);
}

void ScoreBadge(Renderer& r, int kills, float s, bool spent)
{
    constexpr float glass[] = {.045f, .09f, .15f, .6f};
    constexpr float ivory[] = {1,.94f,.8f,1};
    const std::string score = std::to_string(kills);
    const auto label=Tr("击杀");
    const float numberX=61*s+r.MeasureText(label,21*s);
    const float w=numberX+15*s+r.MeasureText(score,32*s);
    const float x = r.width - w - 17 * s;
    const float y = r.height - 63 * s;
    r.RoundRect(x, y, w, 46 * s, 14 * s, glass);
    Portrait(r, x + 26 * s, y + 20 * s, 31 * s, sand, false, spent);
    r.Label(x + 51 * s, y + 12 * s, 21 * s, label, ivory, .8f*s);
    r.Label(x + numberX, y + 7 * s, 32 * s, score, white, 1.25f * s);
}

void Standings(App& app, float s)
{
    constexpr float shadow[] = {.045f, .10f, .19f, .22f};
    constexpr float paper[] = {.96f, .98f, 1, .96f};
    constexpr float local[] = {1, .90f, .68f, 1};
    constexpr float active[] = {.08f, .48f, .36f, 1};
    constexpr float waiting[] = {.43f, .49f, .56f, 1};
    Renderer& r = app.r;
    const auto rows=std::count_if(app.bots.begin(),app.bots.end(),[](const Bot &b){return !b.kicked;});
    s=std::min(s,r.height/(110+48*float(rows)));
    const float w = 572 * s;
    const float h = (84 + 48 * float(rows)) * s;
    const float x = (r.width - w) * .5f, y = (r.height - h) * .5f;
    r.RoundRect(x, y + 5 * s, w, h, 20 * s, shadow);
    r.RoundRect(x, y, w, h, 20 * s, paper);
    r.RoundRect(x + 9 * s, y + 9 * s, w - 18 * s, 54 * s, 13 * s, local);

    auto value = [&](float cy, std::string_view text, const float color[4]) {
        const float size = 24 * s;
        r.Label(x + w - 23 * s - r.MeasureText(text, size), cy - size * .5f, size, text, color);
    };
    auto player=[&](float cy,float font,const std::string &name) {
        const float size=font*std::min(1.f,280*s/std::max(1.f,r.MeasureText(name,font)));
        r.Label(x+74*s,cy-size*.5f,size,name,ink);
    };
    Portrait(r, x + 40 * s, y + 34 * s, 34 * s, sand, false, !app.doubleJump);
    player(y+34*s,24*s,app.PeerName(app.network.Id()));
    value(y + 36 * s, app.spectator ? i18n::Text("正在旁观") : Format("{0} 击杀",{std::to_string(app.kills)}), ink);
    int visible=0;
    for(size_t i = 0; i < app.bots.size(); ++i)
    {
        const Bot& bot = app.bots[i];
        if(bot.kicked) continue;
        const float cy = y + (93 + 48 * float(visible++)) * s;
        Portrait(r, x + 40 * s, cy - 1.5f * s, 29 * s, sand, !bot.alive, !bot.doubleJump);
        player(cy,22*s,bot.peerId ? app.PeerName(bot.peerId) : app.TargetName(int(i)));
        if(bot.spectator) value(cy,Tr("正在旁观"),waiting);
        else if(bot.alive)
            value(cy, Tr("游戏中"), active);
        else
            value(cy, Format("{0} 秒后重生",{std::to_string(int(std::ceil(bot.respawn)))}), waiting);
    }
}

} // namespace

void App::DrawHUD()
{
    const float width = float(r.width), height = float(r.height);
    // Reference height is 900px. In tall windows protect the space between
    // the tenth heart and the clock; in small windows keep labels legible.
    const float s = std::min({std::max(height / 900, .72f), width / 760, height / 480});
    if(!spectator) Meters(*this, s);
    if(showFps) {
        constexpr float bg[]={.043f,.082f,.136f,.48f};
        constexpr float ice[]={.80f,.94f,1,1};
        const bool watching=spectator && following>=0 && following<int(bots.size());
        const auto p=watching ? bots[following].pos : spectator ? camEye : player;
        const std::string ping=!network.Connected() ? i18n::Text("本地") :
            network.Ping()<0 ? "--" : std::to_string(network.Ping())+" ms";
        char pos[120],speed[80];
        std::snprintf(pos,sizeof(pos),"X %.1f    Y %.1f    Z %.1f",p.x,p.y,p.z);
        std::snprintf(speed,sizeof(speed),"%.1f u/s",Len(watching?bots[following].velocity:velocity));
        const std::string channel=!network.Connected() ? "" : network.Udp() ? " UDP" : " TCP";
        const std::string stats=(fps>0?std::to_string(int(std::round(fps))):"--")+
            " FPS    Ping "+ping+channel;
        const float w=std::max({244*s,r.MeasureText(pos,20*s)+28*s,r.MeasureText(stats,22*s)+28*s});
        const float x=width-w-14*s;
        r.RoundRect(x,12*s,w,89*s,12*s,bg);
        r.Label(x+13*s,17*s,22*s,stats,white,1.1f*s);
        r.Label(x+13*s,45*s,20*s,pos,ice,1.f*s);
        r.Label(x+13*s,70*s,20*s,spectator && !watching ? i18n::Text("自由旁观") : Format("速度  {0}",{speed}),ice,1.f*s);
    }

    const int elapsed = int(time);
    const std::string clock = std::to_string(elapsed / 60) + (elapsed % 60 < 10 ? ":0" : ":")
                              + std::to_string(elapsed % 60);
    r.Label(std::round((width - r.MeasureText(clock, 34 * s)) * .5f), 6 * s,
            34 * s, clock, white, 1.8f * s);

    if(scoreboard)
    {
        Standings(*this, s);
        return;
    }

    if(!console.open) killFeed.Draw(r,s,showFps);
    const Bot *watch=spectator && following>=0 && following<int(bots.size()) ? &bots[following] : nullptr;
    if(!spectator) ScoreBadge(r, kills, s, !doubleJump);
    else if(!chat.open && !console.open) {
        constexpr float panel[]={.04f,.07f,.12f,.72f},gold[]={1,.84f,.48f,1};
        std::string who=i18n::Text("自由旁观  ·  可穿墙");
        if(watch) {
            who=watch->peerId ? PeerName(watch->peerId) : TargetName(following);
            who+="    ";
            who+=Tr(!watch->alive ? "等待重生" : followFirst ? "第一人称" :
                    followOrbit==2 ? "过肩视角" : followOrbit==3 ? "正面视角" : "第三人称");
        }
        const auto info=Tr(watch ? "左右键切人     F5 / F6 / F7 视角     滚轮调距     右键自由旁观" :
            "左键选人     左右键切人     WASD 移动     空格上升     Ctrl 下降");
        const float lineWidth=std::max(r.MeasureText(info,18*s),r.MeasureText(who,23*s));
        const float fit=std::min(1.f,(width-64*s)/std::max(1.f,lineWidth));
        const float w=lineWidth*fit+48*s;
        r.RoundRect((width-w)*.5f,height-86*s,w,72*s,15*s,panel);
        r.Label((width-r.MeasureText(who,23*s*fit))*.5f,height-79*s,23*s*fit,who,gold);
        r.Label((width-r.MeasureText(info,18*s*fit))*.5f,height-49*s,18*s*fit,info,white);
    }
    if(emotes.open || console.open || paused) return;
    const float hit = std::clamp(hitConfirm / .15f, 0.f, 1.f);
    const float diameter = (38 + 9 * hit) * s;
    const float tint[] = {1, 1 - .18f * hit, 1 - .60f * hit, 1};
    if(!spectator && frontView) {
        const auto label=Tr("正面视角  ·  F7 返回");
        r.Label((width-r.MeasureText(label,19*s))*.5f,49*s,19*s,label,white,1.2f*s);
    } else if(!spectator) Icon(r, sights[weapon].cursor, width * .5f, height * .5f, diameter, diameter, tint);
    else if(watch && watch->alive && followOrbit!=3) Icon(r,sights[watch->weapon].cursor,width*.5f,height*.5f,diameter,diameter,tint);
    else if(!watch && !chat.open) {
        r.RoundRect(width*.5f-4*s,height*.5f-4*s,8*s,8*s,4*s,ink);
        r.RoundRect(width*.5f-2.5f*s,height*.5f-2.5f*s,5*s,5*s,2.5f*s,white);
    }
    if(messageTime > 0)
    {
        const auto line=i18n::HudMessage(*this);
        if(line.empty()) return;
        const float alpha = std::clamp(messageTime * 3.5f, 0.f, 1.f);
        const float text[] = {1, .97f, .86f, alpha};
        const float size=25*s*std::min(1.f,(width-40*s)/std::max(1.f,r.MeasureText(line,25*s)));
        r.Label((width - r.MeasureText(line, size)) * .5f, height - ((spectator?130:61) - 7 * alpha) * s,
                size, line, text, 1.7f * s);
    }
}

} // namespace tee
