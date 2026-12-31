#include "Art.h"

namespace ninslash::art {

// The same local frame serves the inventory, floating pickups, first-person
// view and third-person hands. X runs along the barrel or blade.
void DrawWeaponModel(Renderer &r,Weapon w,V3 center,V3 axis,V3 up,float scale,float age)
{
    const V3 z=Normalize(Cross(axis,up));
    const V3 x=Normalize(axis),y=Cross(z,x);
    constexpr uint32_t steel=0xc9cfd6,iron=0x555968,black=0x262633,red=0xe64322,
        orange=0xff7017,cyan=0x39e2ff,gold=0xffbe45,green=0x4ede85;
    auto point=[&](float a,float b,float c=0.f){return center+(x*a+y*b+z*c)*scale;};
    auto box=[&](float a,float b,float length,float h,float width,uint32_t color,float angle=0.f,float depth=0.f) {
        const V3 u=x*std::cos(angle)+y*std::sin(angle),v=Cross(z,u);
        r.Draw(r.block,Basis(u*(length*scale),v*(h*scale),z*(width*scale),point(a,b,depth)),
               Color::Hex(color),scale*.016f,Paint::Satin);
    };
    auto tube=[&](float a,float b,float len,float d,uint32_t color) {
        Rod(r,point(a-len*.5f,b),point(a+len*.5f,b),d*scale,Color::Hex(color),.016f*scale);
    };
    auto wheel=[&](float a,float b,float d,float turn) {
        Rod(r,point(a,b,-.065f),point(a,b,.065f),d*scale,Color::Hex(steel),.018f*scale);
        for(int i=0;i<10;i++) {
            float t=turn+i*PI*.2f;
            box(a+d*.49f*std::cos(t),b+d*.49f*std::sin(t),d*.24f,d*.135f,.086f,iron,t+.54f);
        }
        Rod(r,point(a,b,-.095f),point(a,b,.095f),d*.41f*scale,Color::Hex(red),.02f*scale);
    };
    if(module::Valid(w)) {
        constexpr uint32_t paint[]={orange,red,cyan,green,0xb082ff,gold,0xe44d34,0x4dcac4};
        const int f=module::Frame(w),t=module::Tip(w);
        const auto color=paint[f];
        if(f>=6) {
            tube(-.55f,0,.85f,.145f,black);
            for(int i=0;i<5;i++) tube(-.869f+i*.14f,0,.035f,.156f,iron);
            box(-.14f,0,.175f,.44f,.2f,color);
            if(f==7) {
                wheel(-.16f,0,.44f,age<.18f ? age*14 : 0);
                box(-.61f,-.215f,.639f,.078f,.147f,color);
            }
            if(t==1) {
                box(.387f,0,.983f,.417f,.212f,iron);
                box(.405f,-.171f,1.04f,.111f,.224f,steel);
                box(.256f,0,.604f,.129f,.238f,color);
            } else if(t==3) {
                tube(.394f,0,1.14f,.134f,iron);
                box(.855f,-.177f,.213f,.51f,.123f,steel,-.44f);
                box(.619f,-.39f,.366f,.119f,.131f,color,.03f);
            } else {
                const float length=t==0 ? .87f : 1.062f;
                box(length*.5f-.06f,0,length,t==4 ? .296f : .213f,.105f,t==5 ? iron : steel);
                box(length-.089f,.008f,.146f,.224f,.109f,steel,-.41f);
                if(t==4) for(int i=0;i<8;i++)
                    box(.044f+i*.115f,-.153f,.076f,.105f,.087f,black,-.51f);
                if(t==2 || t==5) {
                    box(.405f,0,.959f,.084f,.139f,t==2 ? cyan : orange);
                    if(t==5) for(int i=0;i<4;i++) box(.12f+i*.208f,.103f,.084f,.12f,.145f,gold,-.26f);
                }
            }
            return;
        }
        // Receiver and stock depend only on the frame. The shared collar
        // at x=.2 keeps every barrel attached across all 42 pairings.
        box(-.393f,-.199f,.229f,.442f,.195f,color,-.34f);
        box(-.343f,.042f,.76f,.349f,.301f,iron);
        box(-.145f,.076f,.631f,.369f,.354f,steel);
        box(-.157f,.08f,.417f,.194f,.37f,black);
        tube(.184f,.054f,.1f,.356f,black);
        if(f==0 || f==3 || f==5) {
            box(-.705f,.032f,.393f,.258f,.243f,color,.17f);
            for(int i=0;i<3;i++) box(-.291f+i*.122f,.085f,.062f,.135f,.394f,color,-.22f);
            if(f==3) {
                tube(-.178f,.366f,.645f,.152f,black);
                tube(.113f,.366f,.087f,.224f,green);
            } else if(f==5) wheel(-.12f,-.201f,.323f,.21f);
            else box(-.023f,-.243f,.197f,.284f,.199f,black,.14f);
        } else if(f==1) {
            tube(-.667f,.057f,.426f,.439f,black);
            tube(-.815f,.057f,.089f,.48f,red);
            for(int i=0;i<3;i++) box(-.27f+i*.143f,.009f,.082f,.285f,.39f,red);
        } else {
            tube(-.574f,.119f,.458f,.25f,color);
            for(int i=0;i<4;i++) tube(-.737f+i*.098f,.119f,.037f,.28f,black);
            box(-.146f,.068f,.341f,.107f,.395f,color);
            if(f==4) box(-.146f,.29f,.501f,.081f,.19f,color);
            else box(-.103f,-.221f,.255f,.19f,.171f,cyan);
        }
        if(t==0 || t==2 || t==6) {
            const float length=t==0 ? .65f : .876f;
            tube(.203f+length*.5f,.054f,length,t==0 ? .172f : .113f,iron);
            tube(.159f+length,.054f,.16f,.209f,black);
            if(t==2) box(.422f,.198f,.321f,.085f,.163f,color);
            if(t==6) for(float sign:{-1.f,1.f}) {
                box(.614f,.054f+sign*.135f,.804f,.073f,.132f,black);
                box(.614f,.054f+sign*.135f,.697f,.034f,.15f,cyan);
            }
        } else if(t==1 || t==3) {
            for(int i=-1;i<=1;i++)
                tube(.532f,.054f+i*(t==1 ? .162f : .105f),t==1 ? .571f : .712f,t==1 ? .143f : .09f,iron);
            box(.407f,.054f,.187f,t==1 ? .527f : .373f,.28f,color);
            if(t==3) tube(.794f,.054f,.095f,.359f,black);
        } else {
            tube(.55f,.054f,.707f,.253f,t==4 ? cyan : gold);
            for(int i=0;i<5;i++) tube(.274f+.132f*i,.054f,.053f,t==4 ? .306f : .392f,black);
            if(t==5) for(float sign:{-1.f,1.f}) box(.56f,.054f+sign*.218f,.692f,.078f,.206f,color);
            tube(.906f,.054f,.14f,.374f,steel);
        }
        return;
    }
    if(w==Shuriken || w==Boomerang) {
        for(int i=0;i<(w==Shuriken ? 4 : 2);i++) {
            float a=(i-.5f)*PI*.5f;
            box(.26f*std::cos(a),.26f*std::sin(a),.65f,.158f,.082f,w==Shuriken ? steel : orange,a);
            box(.5f*std::cos(a),.5f*std::sin(a),.26f,.085f,.09f,w==Shuriken ? iron : black,a+.46f);
        }
        Rod(r,point(0,0,-.088f),point(0,0,.088f),.28f*scale,Color::Hex(black),.02f*scale);
        Rod(r,point(0,0,-.1f),point(0,0,.1f),.144f*scale,Color::Hex(cyan),0);
        return;
    }
    if(SwingWeapon(w)) {
        tube(-.53f,0,.81f,.145f,black);
        for(int i=0;i<4;i++) tube(-.88f+i*.19f,0,.038f,.17f,iron);
        if(w==Sword) {
            box(-.21f,0,.14f,.53f,.18f,red);
            box(.42f,0,1.19f,.27f,.11f,steel);
            box(.4f,0,1.13f,.078f,.132f,cyan);
            box(.976f,.015f,.144f,.29f,.115f,steel,-.43f);
        } else if(w==Scythe) {
            tube(.35f,0,1.37f,.106f,red);
            box(.89f,.17f,.245f,.95f,.129f,steel,-.16f);
            box(.77f,-.495f,.179f,.57f,.107f,steel,-.55f);
            box(.56f,-.77f,.106f,.26f,.076f,red,-.83f);
            box(.9f,0,.26f,.24f,.21f,black);
        } else if(w==SpikedBat) {
            tube(.34f,0,1.38f,.285f,iron);
            for(int i=0;i<5;i++) {
                tube(-.14f+.245f*i,0,.056f,.316f,red);
                for(float sign:{-1.f,1.f})
                    box(-.14f+.245f*i,sign*.197f,.087f,.18f,.088f,steel,-sign*.33f);
            }
        } else {
            box(-.18f,0,.42f,.6f,.2f,orange);
            for(int i=-1;i<=1;i++) {
                box(.32f,.21f*i,.78f,.106f,.126f,steel,i*.105f);
                box(.76f,.212f*i,.29f,.088f,.103f,iron,-i*.349f);
            }
        }
        return;
    }

    const uint32_t accent=w==Cryo || w==ArcPistol ? cyan : w==Bouncer ? green :
                          w==Flamer || w==Chainsaw ? orange : w==Cluster ? 0xa578ee : red;
    box(-.39f,-.192f,.249f,.51f,.214f,accent,-.34f);
    box(-.24f,-.038f,.36f,.136f,.235f,black);
    if(w==Chainsaw) {
        box(-.423f,.035f,.98f,.424f,.369f,orange);
        box(-.503f,.18f,.724f,.18f,.401f,black);
        box(-.394f,.312f,.092f,.39f,.438f,iron);
        box(.46f,.028f,1.08f,.32f,.119f,steel);
        tube(.01f,.03f,.16f,.413f,black);
        const float t=age<.18f ? std::fmod(age*18,1.f) : 0;
        for(float s:{-1.f,1.f}) for(int i=0;i<9;i++)
            box(.128f+.098f*(i+s*t),.028f+s*.171f,.076f,.063f,.154f,iron,.33f);
        return;
    }
    if(w==Bazooka) {
        tube(0,.08f,1.85f,.439f,iron);
        tube(-.85f,.08f,.21f,.566f,black);
        tube(.81f,.08f,.26f,.58f,black);
        tube(.943f,.08f,.028f,.408f,orange);
        box(-.07f,.08f,.873f,.481f,.465f,steel);
        box(-.09f,.08f,.565f,.256f,.49f,black);
        box(-.11f,.08f,.371f,.117f,.51f,red);
        box(-.074f,.366f,.284f,.137f,.163f,black);
        return;
    }
    if(w==Flamer) {
        tube(.21f,.054f,1.29f,.155f,iron);
        tube(.729f,.054f,.401f,.32f,black);
        box(-.399f,.054f,.489f,.244f,.238f,steel);
        box(.048f,-.186f,.262f,.425f,.244f,red,-.47f);
        box(.048f,-.186f,.275f,.121f,.269f,gold,-.47f);
        for(int i=0;i<3;i++) tube(.584f+i*.13f,.054f,.045f,.34f,iron);
        Oval(r,point(.963f,.054f),V3{.117f,.081f,.081f}*scale,Color::Hex(orange),0,Paint::Flat);
        return;
    }
    box(-.12f,.059f,.908f,.403f,.344f,steel);
    box(-.13f,.242f,.682f,.097f,.242f,black);
    box(-.17f,.067f,.536f,.198f,.371f,iron);
    for(int i=0;i<3;i++) box(-.336f+.142f*i,.075f,.078f,.153f,.395f,accent,-.126f);
    if(w==ArcPistol) {
        tube(.38f,.061f,.29f,.243f,black);
        for(float s:{-1.f,1.f}) box(.47f,.052f+s*.124f,.359f,.079f,.174f,cyan);
        return;
    }
    box(-.71f,.012f,.386f,.257f,.267f,accent,.18f);
    tube(.58f,.057f,.719f,.254f,black);
    if(w==Harpoon) {
        tube(.49f,.23f,1.14f,.085f,steel);
        for(float s:{-1.f,1.f}) box(.9f,.23f+s*.064f,.274f,.064f,.107f,red,-.52f*s);
        wheel(.164f,-.152f,.338f,0);
    } else if(w==SawLauncher) {
        wheel(.562f,.158f,.695f,age<.25f ? age*19 : 0);
        box(.53f,-.04f,.839f,.16f,.342f,red);
    } else if(w==Cluster) {
        for(int i=-1;i<=1;i++) tube(.568f,.064f+.196f*i,.663f,.18f,iron);
        box(.447f,.062f,.123f,.636f,.329f,accent);
        box(-.083f,-.25f,.323f,.369f,.25f,black,-.25f);
    } else {
        for(int i=0;i<4;i++) tube(.39f+.132f*i,.057f,.077f,w==Cryo ? .342f : .296f,accent);
        tube(.87f,.057f,.17f,.381f,iron);
        tube(.967f,.057f,.042f,.242f,accent);
        if(w==Cryo) tube(-.078f,.364f,.664f,.16f,cyan);
        else box(.096f,-.197f,.255f,.208f,.265f,green);
    }
}
} // namespace ninslash::art
