#include "KillFeed.h"
#include "Localization.h"
#include "Renderer.h"

namespace tee {
namespace {
std::string Fit(const Renderer &r,std::string name,float font,float available)
{
    if(r.MeasureText(name,font)<=available) return name;
    while(!name.empty()) {
        auto i=name.size()-1;
        while(i && (name[i]&0xc0)==0x80) --i;
        name.resize(i);
        if(r.MeasureText(name+"...",font)<=available) return name+"...";
    }
    return "...";
}
}

void KillFeed::Draw(Renderer &r,float scale,bool stats) const
{
    constexpr const char *icons[WeaponCount]={
        "weapon_hammer_body","weapon_gun_body","weapon_shotgun_body","weapon_grenade_body","weapon_laser_body"
    };
    const float font=20*scale;
    const float right=r.width-14*scale;
    float y=Top(stats)*scale;
    const float budget=std::min(196*scale,r.width*.185f);
    for(const auto &entry:entries) {
        const float a=entry.Opacity();
        const float bg[]={.032f,.063f,.12f,.78f*a},gold[]={1,.83f,.45f,a};
        const float light[]={.95f,.98f,1,a},red[]={1,.59f,.52f,a};
        const auto left=Fit(r,entry.killer,font,budget);
        const auto victim=Fit(r,entry.suicide ? i18n::Text("自杀") : entry.victim,font,budget);
        const float x2=right-13*scale-r.MeasureText(victim,font);
        const float x1=x2-58*scale-r.MeasureText(left,font);
        r.RoundRect(x1-13*scale,y,right-x1+13*scale,36*scale,10*scale,bg);
        r.Label(x1,y+7*scale,font,left,gold);
        r.Label(x2,y+7*scale,font,victim,entry.suicide ? red : light);
        const float cx=x2-29*scale;
        if(entry.cause==Death::World)
            r.Label(cx-10*scale,y+6*scale,font,">",red);
        else if(entry.cause==Ninja) {
            r.RoundRect(cx-21*scale,y+16*scale,13*scale,5*scale,2*scale,red);
            r.RoundRect(cx-8*scale,y+15*scale,30*scale,6*scale,3*scale,light);
            r.RoundRect(cx-10*scale,y+10*scale,4*scale,16*scale,2*scale,gold);
        }
        else if(const auto *sprite=tee3d::assets::FindSprite(icons[entry.cause])) {
            const auto &atlas=r.gameAtlas;
            const auto uv=tee3d::assets::Uv(*sprite,atlas.width,atlas.height);
            const float unit=scale*std::min(44.f/sprite->packed.width,29.f/sprite->packed.height);
            const float w=unit*sprite->packed.width,h=unit*sprite->packed.height;
            r.SpriteUI(atlas,cx-w*.5f,y+18*scale-h*.5f,w,h,uv[0],uv[1],uv[2],uv[3],light);
        }
        y+=41*scale;
    }
}
} // namespace tee
