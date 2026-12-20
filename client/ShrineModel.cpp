#include "Art.h"

namespace tee::art {
namespace {

// Local +Z faces out of the jaws. Bake the repeated tiles, beams, teeth and
// horns once; the opening jaw, ribs and skulls use separate transforms.
constexpr V3 X{1,0,0}, Z{0,0,1};
constexpr uint32_t Ink=0x07060a, Bone=0xece1ca, Gold=0xb09370;
constexpr uint32_t Timber=0x41292a, Lacquer=0xb2a794, Tile=0x28252a;

struct Builder {
    std::vector<Vertex> v;

    void Face(V3 a,V3 b,V3 c,V3 d,uint32_t rgb)
    {
        V3 n=Normalize(Cross(b-a,c-a));
        Color col=Color::Hex(rgb);
        v.insert(v.end(),{{a,n,col},{b,n,col},{c,n,col},{a,n,col},{c,n,col},{d,n,col}});
    }

    void Box(V3 p,V3 size,uint32_t rgb)
    {
        V3 x=X*(size.x*.5f),y=Up*(size.y*.5f),z=Z*(size.z*.5f);
        auto sides=[&](V3 a,V3 b,V3 c) {
            Face(p+c-a-b,p+c+a-b,p+c+a+b,p+c-a+b,rgb);
            Face(p-c-a+b,p-c+a+b,p-c+a-b,p-c-a-b,rgb);
        };
        sides(x,y,z);
        sides(y,z,x);
        sides(z,x,y);
    }

    void Oval(V3 p,V3 size,uint32_t rgb,float tilt=0)
    {
        V3 x=(X*std::cos(tilt)+Up*std::sin(tilt))*size.x;
        V3 y=(Up*std::cos(tilt)-X*std::sin(tilt))*size.y;
        auto point=[&](int j,int k) {
            float a=PI*j/6,b=PI*(k/7.f-.5f);
            return p+(x*std::cos(a)+Z*std::sin(a))*std::cos(b)+y*std::sin(b);
        };
        for(int k=0;k<7;++k)
            for(int j=0;j<12;++j)
                Face(point(j,k),point(j,k+1),point(j+1,k+1),point(j+1,k),rgb);
    }

    void Beam(V3 a,V3 b,float r,float tip,uint32_t rgb,int sides=8)
    {
        V3 axis=Normalize(b-a);
        V3 x=Normalize(Cross(axis,std::abs(axis.y)>.95f ? X : Up));
        V3 y=Cross(axis,x);
        auto ray=[&](int j) {
            float t=2*PI*j/sides;
            return x*std::cos(t)+y*std::sin(t);
        };
        for(int j=0;j<sides;++j) {
            V3 u=ray(j),w=ray(j+1);
            Face(a+u*r,a+w*r,b+w*tip,b+u*tip,rgb);
            if(tip>0) Face(b,b+u*tip,b+w*tip,b,rgb);
        }
    }

    // Tapered curved horns, with an ochre root and uneven growth bands.
    void Horn(V3 p,V3 bend,V3 end,float r,uint32_t col=Bone)
    {
        // Shared rings perpendicular to the Bezier tangent avoid the
        // open wedges between straight cones when a horn fills the frame.
        V3 normal=Normalize(Cross(bend,end));
        constexpr int steps=10;
        std::array<V3,10> last{},ring{};
        for(int i=0;i<=steps;++i) {
            float t=float(i)/steps;
            V3 center=p+bend*(2*t*(1-t))+end*(t*t);
            V3 axis=Normalize(bend*(1-2*t)+end*t);
            V3 tangent=Cross(axis,normal);
            float radius=r*(1-t)*(1+.032f*std::sin(47*t));
            for(int j=0;j<10;++j) {
                float a=j*PI*.2f;
                ring[j]=center+(normal*std::cos(a)+tangent*std::sin(a))*radius;
            }
            if(i) {
                uint32_t tone=i==1 ? 0x985440 : i==3 ? 0xd6b28d : col;
                for(int j=0;j<10;++j) {
                    int k=(j+1)%10;
                    Face(last[j],last[k],ring[k],ring[j],tone);
                }
            }
            last=ring;
        }
    }

    void Skull(V3 p,float s,float lean)
    {
        const size_t begin=v.size();
        auto at=[&](float x,float y,float z) {
            return p+V3{x*std::cos(lean)-y*std::sin(lean),y*std::cos(lean)+x*std::sin(lean),z}*s;
        };
        auto lobe=[&](float x,float y,float z,V3 axes,uint32_t col,float a=0) {
            Oval(at(x,y,z),axes*s,col,a+lean);
        };
        lobe(0,.16f,0,{.79f,.74f,.60f},Bone);
        lobe(0,-.52f,.35f,{.45f,.85f,.46f},0xe7ceb2);
        for(float sign:{-1.f,1.f}) {
            Horn(at(sign*.57f,.49f,0),V3{sign*1.13f,.21f,.2f}*s,
                 V3{sign*.94f+lean,1.49f+.19f*sign,-.11f}*s,.265f*s);
            lobe(.62f*sign,-.08f,.18f,{.26f,.36f,.32f},0xcbb197);
            lobe(.457f*sign,.128f,.524f,{.265f,.235f,.17f},Ink,sign*.41f);
            lobe(.41f*sign,.365f,.524f,{.267f,.071f,.077f},Bone,sign*.36f);
            Beam(at(.71f*sign,.19f,.49f),at(.66f*sign,-.29f,.416f),.063f*s,.036f*s,Bone,5);
            Beam(at(.336f*sign,-.07f,.6f),at(.22f*sign,-.34f,.734f),.015f*s,0,Ink,4);
            Beam(at(.58f*sign,-.09f,.52f),at(.59f*sign,-.28f,.49f),.014f*s,0,Ink,4);
            lobe(.13f*sign,-.82f,.742f,{.094f,.38f,.091f},Ink,sign*.17f);
            lobe(.27f*sign,-.97f,.55f,{.085f,.34f,.14f},Bone,sign*.2f);
            for(int j=0;j<3;++j)
                lobe((j+.5f)*sign*.103f,-1.28f,.57f,{.047f,.15f,.11f},Bone);
        }
        Beam(at(0,.79f,.28f),at(-.06f,.37f,.61f),s*.023f,0,0x622725,4);
        // All vertices of a skull share a pivot. The centre breaks through
        // first; the oblique ones roll in from the sides a few frames later.
        for(size_t i=begin;i<v.size();++i) {
            v[i].u=p.x;
            v[i].v=p.y;
        }
    }

    void Roof()
    {
        // Concave tile courses with a steep upward curl at each corner.
        for(float side:{-1.f,1.f}) {
            auto at=[&](float u,float t) {
                float edge=u*u*u*u;
                return V3{u*(5.2f+3.65f*t),7.94f+2.93f*(1-t)*(1-t)+
                          edge*(.39f+1.14f*t*t),side*4.97f*t};
            };
            for(int i=-26;i<26;++i) {
                float u=i/26.f,w=(i+1)/26.f;
                for(int j=0;j<8;++j) {
                    float t=j/8.f,k=t+.125f;
                    V3 a=at(u,t),b=at(w,t),c=at(w,k),d=at(u,k);
                    Face(a,d,c,b,j%2 ? Tile : 0x45303a);
                    Beam(a,d,.069f,.085f,0x64505a,5);
                    Beam(d,c,.035f,.035f,Ink,4);
                }
                V3 edge=at(u,1),next=at(w,1);
                for(int j=0;j<3;++j) {
                    V3 drop=Up*(.21f*j);
                    Beam(edge-drop,next-drop,.117f,.117f,j==1 ? Gold : Ink,6);
                }
                V3 end=edge+Z*side*.16f;
                Beam(edge,end,.158f,.153f,Tile);
                Beam(end,end+Z*side*.025f,.083f,.083f,Gold);
                Beam(edge-Up*.54f,at(u,.28f)-Up*1.57f,.104f,.114f,i%2 ? Ink : Bone,5);
                Beam(edge-Up*.54f,edge-Up*.54f+Z*(side*.1f),.079f,.079f,Bone,4);
                if(i%2==0) Box(edge-Up*.754f-Z*(side*.47f),{.38f,.26f,.82f},Timber);
            }
            for(float s:{-1.f,1.f}) {
                V3 p=at(s,1);
                for(int j=0;j<8;++j) {
                    V3 a=at(s,j/8.f),b=at(s,(j+1)/8.f);
                    Beam(a,b,.19f,.19f,Tile);
                    Beam(a+Up*.16f,b+Up*.16f,.076f,.076f,Gold);
                    Oval(a+Up*.27f,{.114f,.15f,.14f},Gold);
                }
                Horn(p,V3{s*.69f,.2f,0},V3{s*.87f,1.42f,-side*.41f},.24f,Gold);
                Horn(at(s,0),V3{s*.61f,0,0},V3{s*.97f,1.12f,0},.33f,Gold);
            }
        }
        Beam({-5.5f,10.98f,0},{5.5f,10.98f,0},.29f,.29f,Ink);
        for(int i=-14;i<=14;++i)
            Oval({i*.36f,11.18f,0},{.174f,.23f,.20f},Gold);
        for(float s:{-1.f,1.f}) {
            Horn({0,11.14f,0},{s*1.47f,.21f,0},{s*1.91f,1.01f,0},.2f);
            for(int i=0;i<4;++i)
                Horn({s*(4.48f+.27f*i),11.14f,0},{s*.47f,.12f,0},{s*.62f,.38f+.21f*i,0},.16f);
        }
    }

    void Temple()
    {
        Roof();
        for(int i=0;i<3;++i) {
            Box({0,.29f+i*.46f,0},{13.4f-i,.46f,7.3f-i*.61f},Ink);
        }
        Box({0,4.56f,-.45f},{10,6.38f,4},Ink);
        for(float s:{-1.f,1.f}) {
            for(float z:{-2.8f,2.8f}) {
                V3 p{s*5.16f,0,z};
                Beam(p+Up,p+Up*7.4f,.56f,.48f,Lacquer,16);
                for(int i=-5;i<=5;++i) {
                    float a=i*.26f;
                    V3 out={std::sin(a),0,std::cos(a)};
                    Beam(p+Up*1.7f+out*.557f,p+Up*(4.9f+std::cos(i*4.f))+out*.52f,
                         .023f,.004f,Timber,4);
                }
                for(float h:{1.5f,1.92f,6.1f,6.75f,7.1f}) {
                    Beam(p+Up*h,p+Up*(h+.27f),.59f,.59f,Ink);
                    Beam(p+Up*h,p+Up*(h+.09f),.60f,.60f,Gold);
                }
                for(int j=0;j<3;++j)
                    Box(p+Up*(6.73f+j*.36f),{1.4f+j*.74f,.30f,1.8f+j*.36f},j==1 ? Gold : Timber);
            }
        }
        for(float z:{-2.78f,2.78f}) {
            Box({0,7.5f,z},{14,.68f,.75f},Timber);
            Box({0,7.21f,z},{14.15f,.13f,.86f},Gold);
            for(int j=-12;j<=12;++j)
                Box({j*.54f,7.53f,z},{.31f,.34f,.84f},0xf1bf89);
        }
    }

    void Ribs()
    {
        for(float s:{-1.f,1.f}) {
            for(int j=0;j<7;++j) {
                float f=j/6.f;
                V3 p{s*(2.16f+1.73f*f),5.46f-.74f*f,2.83f-f};
                Horn(p,{s*(.63f+.49f*f),-.42f,.46f},
                     {s*(.54f+f*.43f),-2.26f+.25f*std::cos(j*2.f),.84f},.352f);
            }
        }
    }

    void Teeth(float jaw)
    {
        // Extrude a continuous U-shaped arcade. The front incisors have
        // broad, nearly flat cutting edges; the back teeth turn into shadow.
        auto rim=[&](float u) {
            float a=1.49f*u;
            return V3{2.45f*std::sin(a),jaw>0 ? 6.08f-1.28f*u*u : 2.64f-.33f*u*u,
                      2.23f+1.34f*std::cos(a)};
        };
        constexpr float height[]={-.025f,.014f,.49f,.71f,.83f,.88f};
        constexpr float width[]={.91f,1.f,.995f,.94f,.68f,.30f};
        constexpr float depth[]={.17f,.25f,.30f,.267f,.18f,.09f};
        for(int j=-5;j<5;++j) {
            const float center=(j+.5f)*.2f;
            auto spot=[&](float h,float u,float z) {
                return rim(center+u*.099f)+Up*(jaw*h)+Z*z;
            };
            auto enamel=[&](int k,float u) {
                float chip=.047f*std::sin(21*j+2.6f*u)+.021f*u;
                return spot(height[k]+chip*(1-height[k]),u*width[k],depth[k]-.057f*u*u);
            };
            for(int i=-4;i<4;++i) {
                float a=i*.25f,b=a+.25f;
                for(int k=0;k<5;++k) {
                    V3 p=enamel(k,a),q=enamel(k,b),r=enamel(k+1,b),s=enamel(k+1,a);
                    uint32_t col=k==0 ? 0x77645a : Bone;
                    if(jaw>0) Face(p,q,r,s,col);
                    else Face(q,p,s,r,col);
                }
                Face(enamel(0,b),enamel(0,a),spot(0,a,-.38f),spot(0,b,-.38f),0x413537);
            }
            // Irregular hairline splits and the dark line between adjacent teeth.
            for(float u:{-.975f,-.81f,.35f,.93f}) {
                int end=u<-.96f ? 4 : 1;
                for(int k=0;k<end;++k) {
                    V3 a=enamel(k,u)+Z*.014f,b=enamel(k+1,u)+Z*.014f;
                    if(end==1) {
                        a=b;
                        b=Lerp(b,enamel(2,u-.045f)+Z*.028f,.54f+.34f*std::sin(j*2+u));
                    }
                    Beam(a,b,.012f,end==1 ? 0.f : .01f,Ink,4);
                }
            }
            // One continuous bone ridge recedes into the roof. Keep its
            // surface behind the enamel rather than overlapping the teeth.
            for(int i=-4;i<4;++i) {
                auto ridge=[&](int m,int k) {
                    float u=m*.25f;
                    float x=center+u*.1f;
                    constexpr float h[]={.27f,.76f,1.06f,1.38f,2.14f};
                    constexpr float z[]={-.18f,.115f,.026f,-.31f,-1.31f};
                    V3 p=rim(x)+Up*(jaw*h[k])+Z*z[k];
                    p.x*=1+.083f*k;
                    p.y+=std::sin(21.f*x)*.05f;
                    return p;
                };
                for(int k=0;k<4;++k) {
                    V3 a=ridge(i,k),b=ridge(i+1,k),c=ridge(i+1,k+1),d=ridge(i,k+1);
                    constexpr uint32_t upper[]={0x877b74,0x99908a,0x433839,0x110c10};
                    constexpr uint32_t lower[]={0xaaa19c,0xe3d6c3,0xe2d6c4,0xa09288};
                    if(jaw>0) Face(a,b,c,d,upper[k]);
                    else Face(b,a,d,c,lower[k]);
                }
            }
        }
    }

    void Ossuary()
    {
        for(float sign:{-1.f,1.f}) {
            for(int i=0;i<5;++i) {
                V3 p{sign*(4.61f+.48f*i),.57f,2.94f-.35f*i};
                Horn(p,{sign*1.86f,.72f,1},{sign*1.66f,2.5f+i*.49f,0},.22f);
            }
            Skull({sign*5.03f,1.94f,3.09f},1.23f,-sign*.50f-.24f);
            Skull({sign*6.64f,1.21f,2.17f},.94f,sign*.81f);
            Skull({sign*3.07f,1.47f+.19f*sign,4.27f},1.24f+.09f*sign,sign*.77f+.31f);
            Skull({sign*1.49f,.98f,4.61f},.82f,-sign*.23f);
            Skull({sign*1.97f,1.84f,3.83f},.96f,sign*1.32f);
            Skull({sign*4.88f,1.01f,4.22f},.82f,-sign*.48f+.46f);
        }
        Skull({0,1.43f,5.12f},1.22f,-.08f);
    }
};
}

void BuildShrine(Renderer &r)
{
    Builder model;
    model.Temple();
    r.CreateMesh(r.sanctuary,model.v);
    model.v.clear();
    model.Ribs();
    r.CreateMesh(r.ribs,model.v);
    model.v.clear();
    model.Teeth(1);
    r.CreateMesh(r.maw,model.v);
    model.v.clear();
    model.Teeth(-1);
    r.CreateMesh(r.jaw,model.v);
    model.v.clear();
    model.Ossuary();
    r.CreateMesh(r.bones,model.v);
}

} // namespace tee::art
