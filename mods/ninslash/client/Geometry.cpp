#include "Renderer.h"

namespace ninslash {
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

std::vector<Vertex> MakeBlock(float radius)
{
    std::vector<Vertex> v;
    const float flat=.5f-radius;
    const float steps[] = {-.5f,-flat-radius*.68f,-flat,flat,flat+radius*.68f,.5f};
    auto at = [=](V3 p) -> Vertex {
        auto inner = [=](float a) { return std::clamp(a,-flat,flat); };
        const V3 center{inner(p.x),inner(p.y),inner(p.z)};
        const V3 n = Normalize(p-center);
        return {center+n*radius,n,{}};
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
    if(SUCCEEDED(hr)) hr = CreateMesh(puff,MakeBall(18,12));
    if(SUCCEEDED(hr)) hr = CreateMesh(spike,Lathe(dart,12));
    if(SUCCEEDED(hr)) hr = CreateMesh(drum,Lathe(mallet,48));
    if(SUCCEEDED(hr)) hr = CreateMesh(stick,Lathe(bar,28));
    if(SUCCEEDED(hr)) hr = CreateMesh(block,MakeBlock(.13f));
    if(SUCCEEDED(hr)) hr = CreateMesh(head,MakeBlock(.34f));
    if(SUCCEEDED(hr)) hr = CreateHookGeometry();

    std::vector<Vertex> corners;
    Face(corners,{{-.5f,-.5f,0},{0,0,1},{},0,1},{{.5f,-.5f,0},{0,0,1},{},1,1},
                 {{.5f,.5f,0},{0,0,1},{},1,0},{{-.5f,.5f,0},{0,0,1},{},0,0});
    if(SUCCEEDED(hr)) hr = CreateMesh(quad,corners);
    return hr;
}

} // namespace ninslash
