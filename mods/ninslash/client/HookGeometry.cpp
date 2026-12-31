#include "Renderer.h"

namespace ninslash {
namespace {

// Both models use +X along the line, with the arrow's point at the origin.
// A link is a tube swept along two straight rails and two semicircles.
// Share normals at the tangencies and seam so the ink pass stays continuous.
std::vector<Vertex> MakeLink()
{
    constexpr int arcSteps=10, crossSteps=10;
    constexpr float rail=.058f, bend=.085f, wire=.026f;
    constexpr int stations=2*(arcSteps+1);
    std::vector<Vertex> mesh;
    mesh.reserve(stations*crossSteps*6);
    auto vertex = [](int station, int slice) -> Vertex {
        const bool left=station>arcSteps;
        const int step=left ? station-(arcSteps+1) : station;
        const float arc=(float(step)/arcSteps+(left?.5f:-.5f))*PI;
        const V3 radial{std::cos(arc),std::sin(arc),0};
        const V3 axis=V3{left?-rail:rail,0,0}+radial*bend;
        const float phase=2*PI*float(slice)/crossSteps;
        const V3 n=radial*std::cos(phase)+V3{0,0,std::sin(phase)};
        return {axis+n*wire,n,{}};
    };
    for(int i=0; i<stations; ++i) {
        const int next=(i+1)%stations;
        for(int j=0; j<crossSteps; ++j) {
            const Vertex a=vertex(i,j), b=vertex(next,j);
            const Vertex c=vertex(next,j+1), d=vertex(i,j+1);
            mesh.insert(mesh.end(),{a,b,c,a,c,d});
        }
    }
    return mesh;
}

// The shoulders project behind the centre notch. Each side has a lighter
// bevel and a raised ridge, so a shallow viewing angle still shows metal.
std::vector<Vertex> MakeTip()
{
    struct Corner { V3 edge, inside, outward; };
    constexpr Corner profile[] = {
        {{0,0,.007f},          {-.069f,0,.041f},       {1,0,0}},
        {{-.535f,.222f,.017f}, {-.452f,.154f,.047f},  {-.68f,.74f,0}},
        {{-.350f,0,.038f},     {-.306f,0,.097f},      {-1,0,0}},
        {{-.535f,-.222f,.017f},{-.452f,-.154f,.047f}, {-.68f,-.74f,0}}
    };
    std::vector<Vertex> mesh;
    auto vertex = [&](int k, float side, bool inset, uint32_t color) -> Vertex {
        const auto &corner=profile[k];
        V3 p=inset ? corner.inside : corner.edge;
        p.z*=side;
        const V3 n=Normalize(corner.outward+V3{0,0,side*(inset?2.15f:.40f)});
        return {p,n,Color::Hex(color)};
    };
    for(int i=0; i<4; ++i) {
        const int j=(i+1)%4;
        const uint32_t tint=i==0 ? 0xf4fbff : i==3 ? 0xcad6df : 0x788295;
        for(float sign : {-1.f,1.f}) {
            const Vertex a=vertex(i,sign,false,tint), b=vertex(j,sign,false,tint);
            const Vertex c=vertex(j,sign,true,tint), d=vertex(i,sign,true,tint);
            if(sign>0) mesh.insert(mesh.end(),{a,b,c,a,c,d});
            else mesh.insert(mesh.end(),{a,c,b,a,d,c});
        }
        const uint32_t edge=0x586273;
        const Vertex a=vertex(i,1,false,edge), b=vertex(i,-1,false,edge);
        const Vertex c=vertex(j,-1,false,edge), d=vertex(j,1,false,edge);
        mesh.insert(mesh.end(),{a,b,c,a,c,d});
    }
    for(float sign : {-1.f,1.f}) {
        for(int wing : {1,3}) {
            const uint32_t body=wing==1 ? 0xa8b4c3 : 0x727d90;
            const Vertex a=vertex(0,sign,true,body), b=vertex(wing,sign,true,body);
            const Vertex c=vertex(2,sign,true,body);
            if((wing==1)==(sign>0)) mesh.insert(mesh.end(),{a,b,c});
            else mesh.insert(mesh.end(),{a,c,b});
        }
    }
    return mesh;
}

} // namespace

HRESULT Renderer::CreateHookGeometry()
{
    const HRESULT hr=CreateMesh(chainLink,MakeLink());
    if(FAILED(hr)) return hr;
    return CreateMesh(hookTip,MakeTip());
}

} // namespace ninslash
