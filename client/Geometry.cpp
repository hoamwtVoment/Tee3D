#include "Renderer.h"
#include "Motion.h"

namespace tee {
namespace {

void Face(std::vector<Vertex> &v, Vertex a, Vertex b, Vertex c, Vertex d)
{
    v.insert(v.end(),{a,b,c,a,c,d});
}

// A section through a surface of revolution about +Z. Explicit normals let
// the flat end-grain, rolled edge, and concave side keep their own profile.
struct Ring {
    float z, radius, nz, nr;
};

std::vector<Vertex> Lathe(std::span<const Ring> rings, int sides)
{
    std::vector<Vertex> v;
    v.reserve((rings.size()-1)*sides*6);
    auto at = [sides](Ring section, int slice) -> Vertex {
        const float u = float(slice)/sides;
        const float x = std::cos(2*PI*u), y = std::sin(2*PI*u);
        return {{x*section.radius,y*section.radius,section.z},
                {x*section.nr,y*section.nr,section.nz},{},u,section.z+.5f};
    };
    for(size_t k = 1; k < rings.size(); ++k) {
        for(int j = 0; j < sides; ++j) {
            Face(v,at(rings[k-1],j),at(rings[k-1],j+1),
                   at(rings[k],j+1),at(rings[k],j));
        }
    }
    return v;
}

std::vector<Vertex> MakeBall(int slices, int stacks)
{
    std::vector<Ring> profile(stacks+1);
    for(size_t i=0; i<profile.size(); ++i) {
        float angle = (float(i)/(profile.size()-1)-.5f)*PI;
        float z = std::sin(angle), r = std::max(0.f,std::cos(angle));
        profile[i] = {z*.5f,r*.5f,z,r};
    }
    return Lathe(profile,slices);
}

// One continuous matte hood. Shape the two sewn corners in the silhouette,
// rather than attaching round tufts or putting a second face on the ball.
std::vector<Vertex> MakeNinjaHood()
{
    auto v=MakeBall(64,36);
    for(auto &vert:v) {
        const V3 n=vert.normal;
        const float dx=(std::abs(n.x)-.61f)*5;
        const float corner=n.y>.42f ? .085f*std::exp(-dx*dx-6*n.z*n.z) : 0;
        vert.position=n*(.8f+corner);
        const float rim=std::clamp((n.x*.42f-n.y-.37f)*4,0.f,1.f);
        vert.color={1+.55f*rim,1+.43f*rim,1+.48f*rim,1};
    }
    // Curved cloth fold just below the eyes, flush with the hood.
    auto fold=[](int i,bool bottom) {
        const float t=i/20.f-1;
        const float x=.53f*t;
        const float y=-.043f+.046f*t*t-(bottom ? .157f*(1-t*t) : 0);
        const V3 p{x,y,std::sqrt(.805f*.805f-x*x-y*y)};
        return Vertex{p,Normalize(p),{1.86f,1.72f,1.74f,1}};
    };
    for(int i=0;i<40;++i)
        Face(v,fold(i,true),fold(i+1,true),fold(i+1,false),fold(i,false));
    return v;
}

// Flat, single-edged blade. The spine ends before the cutting edge so the
// clipped point and the bright bevel read the same from either side.
std::vector<Vertex> MakeNinjaBlade()
{
    using motion::BladePose;
    constexpr float end=BladePose::BladeLength, edge=BladePose::EdgeY;
    // Share corner normals across adjacent faces for an unbroken ink outline.
    constexpr Color bevel=Color::Hex(0xf4ffff);
    Vertex root[]={{{.04f,edge,0},{0,-1,0}},{{.04f,-.032f,-.05f},{0,-.2f,-1}},
                   {{.04f,.11f,-.05f},{0,1,-.6f}},{{.04f,.11f,.05f},{0,1,.6f}},
                   {{.04f,-.032f,.05f},{0,-.2f,1}}};
    Vertex tip[]={{{end,edge,0},{1,-.48f,0}},{{end-.10f,-.032f,-.04f},{.6f,.7f,-.8f}},
                  {{end-.31f,.09f,-.04f},{.3f,1,-.6f}},{{end-.31f,.09f,.04f},{.3f,1,.6f}},
                  {{end-.10f,-.032f,.04f},{.6f,.7f,.8f}}};
    std::vector<Vertex> v;
    for(int i=1;i<5;++i) root[i].color=tip[i].color=Color::Hex(0xb7c0ca);
    for(int i=1;i<4;++i) Face(v,root[i],root[i+1],tip[i+1],tip[i]);
    Face(v,tip[1],tip[2],tip[3],tip[4]);
    for(int i:{0,1,4}) root[i].color=tip[i].color=bevel;
    Face(v,root[0],root[1],tip[1],tip[0]);
    Face(v,root[4],root[0],tip[0],tip[4]);
    v.insert(v.end(),{tip[0],tip[1],tip[4]});
    return v;
}

std::vector<Vertex> MakeBlock()
{
    std::vector<Vertex> v;
    constexpr float steps[] = {-.5f,-.458f,-.37f,.37f,.458f,.5f};
    auto at = [](V3 p) -> Vertex {
        auto inner = [](float a) { return std::clamp(a,-.37f,.37f); };
        const V3 center{inner(p.x),inner(p.y),inner(p.z)};
        const V3 n = Normalize(p-center);
        return {center+n*.13f,n,{}};
    };
    for(V3 normal : {V3{0,0,1}, V3{0,0,-1}, V3{1,0,0}, V3{-1,0,0}, V3{0,1,0}, V3{0,-1,0}}) {
        const V3 axis = std::abs(normal.y)>.5f ? V3{0,0,1} : V3{0,1,0};
        const V3 across = Cross(axis,normal);
        auto corner = [&](int x, int y) {
            return at(normal*.5f + across*steps[x] + axis*steps[y]);
        };
        for(int y=0;y<5;++y)
            for(int x=0;x<5;++x)
                Face(v,corner(x,y),corner(x+1,y),corner(x+1,y+1),corner(x,y+1));
    }
    return v;
}

} // namespace

#ifdef _WIN32
HRESULT Renderer::CreateMesh(Mesh &mesh, std::span<const Vertex> vertices)
{
    D3D11_BUFFER_DESC bd{};
    bd.Usage = D3D11_USAGE_IMMUTABLE;
    bd.ByteWidth = UINT(vertices.size_bytes());
    bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA data{vertices.data(),0,0};
    mesh.count = UINT(vertices.size());
    return dev->CreateBuffer(&bd,&data,&mesh.vertices);
}

#endif
HRESULT Renderer::CreateGeometry()
{
    constexpr Ring mallet[] = {
        {-.5f,0,-1,0}, {-.5f,.428f,-1,0}, {-.496f,.468f,-.9f,.44f},
        {-.479f,.5f,0,1}, {-.442f,.49f,.4f,.92f}, {-.414f,.46f,.11f,.99f},
        {-.20f,.437f,.09f,1}, {0,.43f,0,1}, {.20f,.437f,-.09f,1},
        {.414f,.46f,-.11f,.99f}, {.442f,.49f,-.4f,.92f}, {.479f,.5f,0,1},
        {.496f,.468f,.9f,.44f}, {.5f,.428f,1,0}, {.5f,0,1,0}
    };
    constexpr Ring bar[] = {
        {-.5f,0,-1,0}, {-.5f,.385f,-1,0}, {-.492f,.47f,-.7f,.7f},
        {-.473f,.5f,0,1}, {.473f,.5f,0,1}, {.492f,.47f,.7f,.7f},
        {.5f,.385f,1,0}, {.5f,0,1,0}
    };
    constexpr Ring dart[] = {
        {-.5f,0,-1,0}, {-.5f,.4f,-.5f,.86f}, {-.4f,.5f,.49f,.87f}, {.5f,0,.49f,.87f}
    };
    HRESULT hr = CreateMesh(sphere,MakeBall(52,28));
    if(SUCCEEDED(hr)) hr = CreateMesh(ninjaHood,MakeNinjaHood());
    if(SUCCEEDED(hr)) hr = CreateMesh(ninjaBlade,MakeNinjaBlade());
    if(SUCCEEDED(hr)) hr = CreateMesh(puff,MakeBall(18,12));
    if(SUCCEEDED(hr)) hr = CreateMesh(spike,Lathe(dart,12));
    if(SUCCEEDED(hr)) hr = CreateMesh(drum,Lathe(mallet,48));
    if(SUCCEEDED(hr)) hr = CreateMesh(stick,Lathe(bar,28));
    if(SUCCEEDED(hr)) hr = CreateMesh(block,MakeBlock());
    if(SUCCEEDED(hr)) hr = CreateHookGeometry();

    std::vector<Vertex> corners;
    Face(corners,{{-.5f,-.5f,0},{0,0,1},{},0,1},{{.5f,-.5f,0},{0,0,1},{},1,1},
                 {{.5f,.5f,0},{0,0,1},{},1,0},{{-.5f,.5f,0},{0,0,1},{},0,0});
    if(SUCCEEDED(hr)) hr = CreateMesh(quad,corners);
    return hr;
}

} // namespace tee
