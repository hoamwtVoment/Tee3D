#include "Game.h"
#include "assets/AssetPack.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <string_view>

namespace ninslash {
namespace {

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
constexpr Sight sights[] = {
    {"weapon_hammer_cursor",  nullptr,                     0},
    {"weapon_gun_cursor",     "weapon_gun_projectile",     30},
    {"weapon_shotgun_cursor", "weapon_shotgun_projectile", 34},
    {"weapon_grenade_cursor", "weapon_grenade_projectile", 23},
    {"weapon_laser_cursor",   "weapon_laser_projectile",   27},
};

const Sight &SightFor(int w)
{
    if(Melee(w)) return sights[Hammer];
    if(w==ArcPistol || w==Cryo) return sights[Rifle];
    if(w==Bazooka || w==Cluster) return sights[Grenade];
    if(w==Flamer) return sights[Shotgun];
    return sights[w>=ArcPistol ? Gun : w];
}

void Icon(Renderer& r, std::string_view name, float cx, float cy,
          float w, float h, const float color[4] = white)
{
    using namespace ninslash::assets;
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
    const Sight& sight=SightFor(app.weapon);
    const int ammo=app.ammo[app.weapon],capacity=MaxAmmo(app.weapon);
    const int segments=capacity>0 ? (ammo*10+capacity-1)/capacity : 0;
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
        if(sight.ammo && i < segments)
            Icon(app.r, sight.ammo, x, y + step * 2, sight.ammoSize * scale, sight.ammoSize * scale);
    }
    if(sight.ammo && app.ammo[app.weapon] == 0)
    {
        const float size = 24 * scale;
        Icon(app.r, sight.ammo, y, y + step * 2, size, size, empty);
        app.r.Label(y + step * .6f, y + step * 2 - size * .5f, size, "0", white, 1.5f * scale);
    }
}

// Keep the shoes separate so the air-jump indicator stays visible.
void Portrait(Renderer& r, const Outfit &look, float x, float y, float d, const float color[4], bool out, bool spent)
{
    constexpr float black[] = {.09f,.08f,.11f,1};
    if(!look.tee) {
        const bool robot=look.part[Eyes]>=11 && look.part[Eyes]<=14;
        std::array<std::array<float,4>,PartCount> tint{};
        for(int i=0;i<PartCount;i++) {
            const auto c=Color::Hex(look.rgb[i]);
            tint[i]={c.r,c.g,c.b,1};
        }
        auto shape=[&](float cx,float cy,float w,float h,float radius,const float *fill) {
            r.RoundRect(x+(cx-w*.5f)*d,y+(cy-h*.5f)*d,w*d,h*d,radius*d,fill);
        };
        shape(0,.30f,.68f,.49f,.15f,black);
        shape(0,.30f,.57f,.41f,.11f,tint[Body].data());
        shape(0,-.10f,1,.81f,.25f,black);
        shape(0,-.10f,.90f,.71f,.20f,tint[Head].data());
        if(robot) shape(0,-.10f,.92f,.30f,.10f,black);
        if(look.part[Topper]!=1) shape(0,-.38f,.97f,.30f,.15f,tint[Topper].data());
        if(look.part[Mask]) shape(0,.14f,.84f,.21f,.06f,tint[Mask].data());
        for(float s : {-1.f,1.f}) {
            if(look.part[Eyes]!=10) shape(s*.18f,-.08f,.23f,out ? .055f : .20f,.09f,robot ? tint[Eyes].data() : white);
            if(!robot && !out && look.part[Eyes]!=10) shape(s*.16f,-.08f,.106f,.12f,.05f,tint[Eyes].data());
            shape(s*.23f,.51f,.41f,.24f,.08f,black);
            if(!spent) shape(s*.23f,.51f,.32f,.15f,.05f,tint[Feet].data());
        }
        return;
    }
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

void ScoreBadge(Renderer& r, const Outfit &look, int kills, float s, bool spent)
{
    constexpr float glass[] = {.045f, .09f, .15f, .6f};
    constexpr float ivory[] = {1,.94f,.8f,1};
    const std::string score = std::to_string(kills);
    const float w = 118 * s + r.MeasureText(score, 32 * s);
    const float x = r.width - w - 17 * s;
    const float y = r.height - 63 * s;
    r.RoundRect(x, y, w, 46 * s, 14 * s, glass);
    Portrait(r, look, x + 26 * s, y + 20 * s, 31 * s, sand, false, spent);
    r.Label(x + 51 * s, y + 12 * s, 21 * s, "击杀", ivory, .8f*s);
    r.Label(x + 103 * s, y + 7 * s, 32 * s, score, white, 1.25f * s);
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

    auto value = [&](float cy, const std::string& text, const float color[4]) {
        const float size = 24 * s;
        r.Label(x + w - 23 * s - r.MeasureText(text, size), cy - size * .5f, size, text, color);
    };
    Portrait(r, app.outfit, x + 40 * s, y + 34 * s, 34 * s, sand, false, !app.doubleJump);
    r.Label(x + 74 * s, y + 22 * s, 24 * s, app.PeerName(app.network.Id()), ink);
    value(y + 36 * s, app.spectator ? "旁观" : std::to_string(app.kills)+" 击杀", ink);
    int visible=0;
    for(size_t i = 0; i < app.bots.size(); ++i)
    {
        const Bot& bot = app.bots[i];
        if(bot.kicked) continue;
        const float cy = y + (93 + 48 * float(visible++)) * s;
        Portrait(r, app.BotOutfit(i), x + 40 * s, cy - 1.5f * s, 29 * s, sand, !bot.alive, !bot.doubleJump);
        r.Label(x + 74 * s, cy - 11 * s, 22 * s,
                bot.peerId ? app.PeerName(bot.peerId) : app.TargetName(int(i)), ink);
        if(bot.spectator) value(cy,"旁观",waiting);
        else if(bot.alive)
            value(cy, "游戏中", active);
        else
            value(cy, std::to_string(int(std::ceil(bot.respawn))) + " 秒重生", waiting);
    }
}

} // namespace

void App::DrawHUD()
{
    const float width = float(r.width), height = float(r.height);
    // Reference height is 900px. In tall windows protect the space between
    // the tenth heart and the clock; in small windows keep labels legible.
    const float s = std::min({std::max(height / 900, .72f), width / 760, height / 480});
    if(!spectator) {
        r.HurtEdges(std::clamp(hurtFlash/.18f,0.f,1.f));
        Meters(*this,s);
    }
    if(showFps) {
        constexpr float bg[]={.043f,.082f,.136f,.48f};
        constexpr float ice[]={.80f,.94f,1,1};
        const bool watching=spectator && following>=0 && following<int(bots.size());
        const auto p=watching ? bots[following].pos : spectator ? camEye : player;
        const std::string ping=!network.Connected() ? "本地" :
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
        r.Label(x+13*s,70*s,20*s,spectator && !watching ? "自由旁观" : std::string("速度  ")+speed,ice,1.f*s);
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

    const Bot *watch=spectator && following>=0 && following<int(bots.size()) ? &bots[following] : nullptr;
    if(!spectator && weapon>=ArcPistol) {
        const std::string label=(module::Valid(weapon) ? module::Name(weapon) :
            std::string(1,WeaponKeys[weapon])+"   "+WeaponLabels[weapon])+
            (MaxAmmo(weapon)>0 ? "   "+std::to_string(ammo[weapon])+" / "+std::to_string(MaxAmmo(weapon)) : "");
        constexpr float plate[]={.045f,.075f,.12f,.79f};
        const float w=r.MeasureText(label,21*s)+34*s;
        r.RoundRect(width-w-14*s,height-111*s,w,37*s,9*s,plate);
        r.Label(width-w+3*s,height-104*s,21*s,label,white,1.1f*s);
    }
    if(charge>0 && module::Charged(weapon) && !spectator) {
        const float fill=std::clamp(charge/module::ChargeTime(weapon),0.f,1.f);
        constexpr float base[]={.04f,.08f,.12f,.92f},glow[]={.33f,1,.88f,1};
        r.RoundRect(width*.5f-62*s,height*.5f+42*s,124*s,10*s,5*s,base);
        r.RoundRect(width*.5f-60*s,height*.5f+44*s,120*s*fill,6*s,3*s,glow);
    }
    if(chill>0 && !spectator) r.Label(16*s,112*s,21*s,"冰冻减速",white,1.1f*s);
    if(!spectator) ScoreBadge(r, outfit, kills, s, !doubleJump);
    else if(!chat.open && !console.open) {
        constexpr float panel[]={.04f,.07f,.12f,.72f},gold[]={1,.84f,.48f,1};
        std::string who="自由旁观  ·  可穿墙";
        if(watch) {
            who=watch->peerId ? PeerName(watch->peerId) : TargetName(following);
            who+=!watch->alive ? "    等待重生" : followFirst ? "    第一人称" :
                 followOrbit==2 ? "    过肩视角" : followOrbit==3 ? "    正面视角" : "    第三人称";
        }
        const std::string info=watch ? "左右键切人     F5 / F6 / F7 视角     滚轮调距     右键自由旁观" :
            "左键选人     左右键切人     WASD 移动     空格上升     Ctrl 下降";
        const float w=std::max(r.MeasureText(info,18*s),r.MeasureText(who,23*s))+48*s;
        r.RoundRect((width-w)*.5f,height-86*s,w,72*s,15*s,panel);
        r.Label((width-r.MeasureText(who,23*s))*.5f,height-79*s,23*s,who,gold);
        r.Label((width-r.MeasureText(info,18*s))*.5f,height-49*s,18*s,info,white);
    }
    if(emotes.open || console.open || paused) return;
    const float hit = std::clamp(hitConfirm / .15f, 0.f, 1.f);
    const float diameter = (38 + 9 * hit) * s;
    const float tint[] = {1, 1 - .18f * hit, 1 - .60f * hit, 1};
    if(!spectator && frontView) {
        constexpr auto label="正面视角  ·  F7 返回";
        r.Label((width-r.MeasureText(label,19*s))*.5f,49*s,19*s,label,white,1.2f*s);
    } else if(!spectator) {
        constexpr float nearColor[]={.31f,1,.66f,1}, peerColor[]={.27f,.84f,1,1}, farColor[]={1,.68f,.31f,1};
        const auto hint=HookTarget();
        const float *color=hint==HookHint::Terrain ? nearColor : hint==HookHint::Character ? peerColor :
                           hint==HookHint::Far ? farColor : white;
        const float cx=width*.5f,cy=height*.5f;
        Icon(r,SightFor(weapon).cursor,cx,cy,diameter,diameter,color);
        // Leave the center and hook indicator unobstructed.
        const bool frag=fragFlash>0;
        const float pulse=frag ? fragFlash/.26f : hit;
        if(pulse>0) {
            const float gap=(20+6*pulse)*s,span=(frag ? 13.f : 10.f)*s;
            const float fade=std::min(1.f,pulse*2);
            for(float x:{-1.f,1.f}) for(float y:{-1.f,1.f}) {
                r.HudLine(cx+x*gap,cy+y*gap,x*span,y*span,6*s,Color::Hex(0x16172a,.85f*fade));
                r.HudLine(cx+x*gap,cy+y*gap,x*span,y*span,3*s,Color::Hex(frag ? 0xffb42c : 0xffffff,fade));
            }
        }
        // Longer recoveries close toward the center. Gold marks the tap window.
        const float period=attackAge+fireCooldown;
        if(!respawn && fireCooldown>0 && period>=.24f && period<2.f && !module::Charged(weapon)) {
            const float remaining=fireCooldown/period;
            const float y=cy+36*s;
            const float ready[]={1,.78f,.3f,.96f}, waiting[]={.92f,.95f,1,.8f};
            r.RoundRect(cx-24*s,y-1*s,48*s,5*s,2.5f*s,ink);
            for(float side:{-1.f,1.f}) {
                const float w=22*s*(1-remaining);
                r.RoundRect(cx+(side<0 ? -22*s : 22*s-w),y,w,3*s,1.5f*s,
                            fireCooldown<=.08001f && ammo[weapon]!=0 ? ready : waiting);
            }
        }
        if(threatTime>0 && !respawn) {
            const float a=std::atan2(threatDirection.x,-threatDirection.z)-yaw;
            const float dx=std::sin(a),dy=-std::cos(a);
            const float alpha=std::min(1.f,threatTime*4);
            for(float side:{-1.f,1.f}) {
                const float x=(dx*10+dy*side*13)*s,y=(dy*10-dx*side*13)*s;
                r.HudLine(cx+dx*78*s,cy+dy*78*s,-x,-y,8*s,Color::Hex(0x381524,.8f*alpha));
                r.HudLine(cx+dx*78*s,cy+dy*78*s,-x,-y,5*s,Color::Hex(0xff493d,alpha));
            }
        }
        if(hint!=HookHint::None) {
            const float x=width*.5f,y=height*.5f+diameter*.57f;
            r.RoundRect(x-8*s,y-1*s,16*s,5*s,2.5f*s,ink);
            r.RoundRect(x-7*s,y,14*s,3*s,1.5f*s,color);
        }
    }
    else if(watch && watch->alive && followOrbit!=3) Icon(r,SightFor(watch->weapon).cursor,width*.5f,height*.5f,diameter,diameter,tint);
    else if(!watch && !chat.open) {
        r.RoundRect(width*.5f-4*s,height*.5f-4*s,8*s,8*s,4*s,ink);
        r.RoundRect(width*.5f-2.5f*s,height*.5f-2.5f*s,5*s,5*s,2.5f*s,white);
    }
    if(messageTime > 0 && !message.empty())
    {
        const float alpha = std::clamp(messageTime * 3.5f, 0.f, 1.f);
        const float text[] = {1, .97f, .86f, alpha};
        const float size = 25 * s;
        r.Label((width - r.MeasureText(message, size)) * .5f, height - ((spectator?130:61) - 7 * alpha) * s,
                size, message, text, 1.7f * s);
    }
}

} // namespace ninslash
