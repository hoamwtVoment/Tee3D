#pragma once
#include "Common.h"

namespace ninslash {
enum Weapon : int {
    Hammer, Gun, Shotgun, Grenade, Rifle,
    ArcPistol, Bazooka, Bouncer, Chainsaw, Flamer, Cluster, Shuriken,
    Harpoon, Cryo, SawLauncher, Sword, Scythe, SpikedBat, Boomerang, Claw,
    WeaponCount, // fixed weapons with dedicated keys
    FirstModule=WeaponCount, FirstBlade=FirstModule+6*7, FirstSpin=FirstBlade+6, AllWeapons=FirstSpin+6
};
// Stable recipe IDs are shared by the server, geometry and inventory.
namespace module {
constexpr bool Valid(int w) { return w>=FirstModule && w<AllWeapons; }
constexpr bool Spin(int w) { return w>=FirstSpin && w<AllWeapons; }
constexpr int Frame(int w) { return w<FirstBlade ? (w-FirstModule)/7 : 6+(w-FirstBlade)/6; }
constexpr int Tip(int w) { return w<FirstBlade ? (w-FirstModule)%7 : (w-FirstBlade)%6; }
constexpr int Recipe(int frame,int tip) {
    return frame<6 ? FirstModule+frame*7+tip : FirstBlade+(frame-6)*6+tip;
}
constexpr bool Charged(int w) {
    return Valid(w) && (w<FirstBlade ? Tip(w)==4 || Tip(w)==5 : !Spin(w) && Tip(w)==5);
}
constexpr float ChargeTime(int w) { return Tip(w)==4 ? .55f : 1.f; }
inline constexpr const char *Frames[]={"弹道","爆破","电弧","狙击","光束","反弹","挥砍","旋转"};
inline constexpr const char *Barrels[]={"标准管","散射管","精密管","速射管","蓄力核心","过载电容","穿透管"};
inline constexpr const char *Blades[]={"轻刃","重刃","能量刃","钩刃","锯刃","蓄能刃"};
inline std::string Name(int w) {
    if(!Valid(w)) return "空槽";
    return std::string(Frames[Frame(w)])+" · "+(w<FirstBlade ? Barrels[Tip(w)] : Blades[Tip(w)]);
}

struct Profile {
    float damage,delay,speed,range;
    int ammo,pellets;
};
constexpr Profile Stats(int w) {
    const int f=Frame(w), t=Tip(w);
    if(w>=FirstBlade) {
        constexpr float damage[]={3.5f,5,4,3,2.5f,4.6f};
        constexpr float delay[]={.32f,.59f,.45f,.42f,.27f,.52f};
        constexpr float reach[]={3.3f,3.45f,3.8f,4.1f,2.9f,3.6f};
        return {damage[t]*(Spin(w) ? .32f : 1),delay[t]*(Spin(w) ? .4f : 1),0,
                reach[t]*(Spin(w) ? .78f : 1),-1,1};
    }
    constexpr float damage[]={2,3.4f,2.5f,3.2f,2,1.56f};
    constexpr float delay[]={.28f,.49f,.37f,.5f,.407f,.314f};
    constexpr float speed[]={58,38,50,71,0,53};
    constexpr int ammo[]={25,15,20,15,16,20};
    constexpr float dmgMod[]={1,.35f,1.5f,.68f,1.3f,2,1.15f};
    constexpr float timeMod[]={1,1.25f,1.2f,.6f,.65f,1.5f,1.35f};
    constexpr float ammoMod[]={1,.8f,.65f,1.4f,.8f,.6f,.52f};
    constexpr float speedMod[]={1,1.3f,2.5f,1.4f,1,1,1.2f};
    const bool beam=f==4 || (f==2 && (t==1 || t==2));
    return {damage[f]*dmgMod[t],delay[f]*timeMod[t],beam ? 0.f : speed[f]*speedMod[t],
            t==1 ? 20.f : t==6 ? 56.f : 46.f,int(ammo[f]*ammoMod[t]+.5f),t==1 ? 5 : 1};
}

using Pack=std::array<int,6>;
inline bool Check(const Pack &slots) {
    for(size_t i=0;i<slots.size();i++) {
        if(!slots[i]) continue;
        if(!Valid(slots[i])) return false;
        for(size_t j=0;j<i;j++) if(slots[j]==slots[i]) return false;
    }
    return true;
}
inline std::string Encode(const Pack &slots) {
    std::string text;
    for(int id:slots) {
        text+=char('0'+id/10);
        text+=char('0'+id%10);
    }
    return text;
}
inline bool Decode(std::string_view text,Pack &out) {
    Pack slots{};
    if(text.size()!=slots.size()*2 || text.find_first_not_of("0123456789")!=text.npos) return false;
    for(size_t i=0;i<slots.size();i++) slots[i]=(text[i*2]-'0')*10+text[i*2+1]-'0';
    if(!Check(slots)) return false;
    out=slots;
    return true;
}
} // namespace module

inline constexpr char WeaponKeys[]="1234567890ZXCVBNGHJK";
static_assert(sizeof(WeaponKeys)==WeaponCount+1);
inline constexpr bool SwingWeapon(int w) {
    return (w>=FirstBlade && w<FirstSpin) || w==Hammer || w==Sword || w==Scythe || w==SpikedBat || w==Claw;
}
inline constexpr bool Melee(int w) { return SwingWeapon(w) || w==Chainsaw || module::Spin(w); }
inline constexpr int MaxAmmo(int w) {
    return Melee(w) ? -1 : module::Valid(w) ? module::Stats(w).ammo : w==Flamer || w==Cryo ? 40 : w==Bouncer || w==Shuriken ? 20 : 10;
}
inline constexpr const char *WeaponLabels[]={
    "木锤","手枪","霰弹枪","榴弹炮","激光枪",
    "电击枪","火箭筒","弹跳枪","链锯","火焰喷射器","集束炮","手里剑",
    "鱼叉枪","冰冻枪","锯片发射器","能量剑","镰刀","狼牙棒","回旋镖","利爪"
};
static_assert(std::size(WeaponLabels)==WeaponCount);
} // namespace ninslash
