#pragma once

#include "Renderer.h"
#include "Outfit.h"
#include "Simulation.h"

namespace ninslash::art {

constexpr V3 Up{0,1,0};

struct Palette {
    Color body, hands, feet;
};
inline constexpr Palette Sand{Color::Hex(0xc7a466),Color::Hex(0xe2c28b),Color::Hex(0xa98136)};
inline constexpr Palette Red{Color::Hex(0xe94448),Color::Hex(0xff7475),Color::Hex(0xc53343)};
inline constexpr Palette Blue{Color::Hex(0x3881ef),Color::Hex(0x77adff),Color::Hex(0x2861ce)};
inline Palette Team(int n) { return n < 0 ? Sand : (n==0 ? Red : Blue); }

struct Actor {
    Outfit outfit;
    bool preview{};
    V3 at{}, look{}, velocity{}, hookPoint{};
    float heading{}, phase{}, attackAge{100}, hurt{}, spawn{}, clock{};
    Weapon held{Hammer};
    int team{-1};
    bool airborne{}, hooking{}, firstPerson{}, hammerFromLeft{}, jumpSpent{};
};

inline Color Mix(Color a, Color b, float t)
{
    return {a.r+(b.r-a.r)*t,a.g+(b.g-a.g)*t,a.b+(b.b-a.b)*t,a.a+(b.a-a.a)*t};
}

inline void Oval(Renderer &r, V3 at, V3 axes, Color color, float ink, Paint paint=Paint::Toon)
{
    r.Draw(r.sphere,Pose(at,axes),color,ink,paint);
}

inline void Rod(Renderer &r, V3 a, V3 b, float width, Color color, float ink,
                Paint finish=Paint::Toon)
{
    const float len = Len(b-a);
    if(len<.001f) return;
    const M4 transform = Mul(Mul(Scale(width,width,len),AlignZ(b-a)),Translate((a+b)*.5f));
    r.Draw(r.stick,transform,color,ink,finish);
}

void Picture(Renderer &r, std::string_view name, V3 at, V3 across, V3 up,
             Color tint={}, bool translucent=false);
void DrawHand(Renderer &r,const Actor &actor,V3 at,Color color,float scale=1);
void DrawActor(Renderer &r, const Actor &actor);
void DrawMallet(Renderer &r, const Actor &actor, V3 center, Color hand);
void DrawWeaponModel(Renderer &r,Weapon weapon,V3 center,V3 axis,V3 up,float scale,float age=100);
void DrawHeldItem(Renderer &r, const Actor &actor, V3 center, Color hand);
void DrawPickups(Renderer &r, const Simulation &game);
void DrawEffects(Renderer &r, const Simulation &game);
void DrawBurst(Renderer &r, const Effect &burst,float floor);
void DrawBeam(Renderer &r, const Beam &beam);
void DrawHook(Renderer &r, const Actor &actor);
V3 HookHand(const Actor &actor);
void DrawShadows(Renderer &r, const Simulation &game);
void DrawDevices(Renderer &r,const Arena &arena,float clock);
void DrawTitleIsland(Renderer &r);
void DrawLandscape(Renderer &r, const Simulation &game);

} // namespace ninslash::art
