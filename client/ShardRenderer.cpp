#include "Renderer.h"
#include "Arena.h"

namespace tee {
namespace {
constexpr V3 up{0,1,0};
struct CutData {
    uint32_t count{},pad[3]{};
    std::array<std::array<float,4>,MapShard::Limit*(1+MapShard::MaxEdges)> planes{};
};
static_assert(MapShard::Limit==20 && MapShard::MaxEdges==8 && MapShard::Bound==3.15f); // Sockets

// The source mesh stays immutable. Upload one short plane list to open the
// sockets and one batch for all cut faces and islands, even for a full room.
bool Upload(ID3D11Device *device,ID3D11DeviceContext *ctx,ComPtr<ID3D11Buffer> &buffer,
            UINT type,UINT capacity,const void *data,size_t bytes)
{
    if(!buffer) {
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth=capacity;
        desc.Usage=D3D11_USAGE_DYNAMIC;
        desc.BindFlags=type;
        desc.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
        if(FAILED(device->CreateBuffer(&desc,nullptr,&buffer))) return false;
    }
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if(bytes>capacity || FAILED(ctx->Map(buffer.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&mapped))) return false;
    std::memcpy(mapped.pData,data,bytes);
    ctx->Unmap(buffer.Get(),0);
    return true;
}
}

void Renderer::CutTerrain(std::span<const MapShard> shards)
{
    ID3D11Buffer *bind=nullptr;
    if(!shards.empty()) {
        CutData cuts;
        for(const auto &s:shards) {
            if(cuts.count>=MapShard::Limit) break;
            auto *f=&cuts.planes[cuts.count++*(1+MapShard::MaxEdges)];
            *f={s.home.x,s.home.y,s.home.z,s.depth};
            for(int i=0;i<s.edges;++i)
                f[i+1]={s.normal[i].x,s.normal[i].z,Dot(s.rim[i],s.normal[i]),0};
            for(int i=s.edges;i<MapShard::MaxEdges;++i) f[i+1]=f[1];
        }
        if(Upload(dev.Get(),ctx.Get(),cutPlanes,D3D11_BIND_CONSTANT_BUFFER,sizeof(cuts),&cuts,sizeof(cuts)))
            bind=cutPlanes.Get();
    }
    ctx->PSSetConstantBuffers(1,1,&bind);
}

// Submit a complete domain in one depth-tested pass. Routes through the
// same reusable dynamic upload as the rock faces, not one draw per cut.
void Renderer::DrawCuts(std::span<const Vertex> cuts)
{
    if(cuts.empty()) return;
    constexpr UINT capacity=12288;
    ctx->OMSetDepthStencilState(depthRead.Get(),0);
    ctx->OMSetBlendState(blend.Get(),nullptr,0xffffffff);
    Use(Shader::Decal);
    ctx->PSSetConstantBuffers(1,1,cutPlanes.GetAddressOf());
    SetConstants(M4::Identity(),{},0,0,8);
    while(!cuts.empty()) {
        const auto batch=cuts.first(std::min<size_t>(cuts.size(),capacity));
        if(!Upload(dev.Get(),ctx.Get(),cutBatch.vertices,D3D11_BIND_VERTEX_BUFFER,
                   capacity*sizeof(Vertex),batch.data(),batch.size_bytes())) break;
        cutBatch.count=UINT(batch.size());
        Bind(cutBatch);
        ctx->Draw(cutBatch.count,0);
        cuts=cuts.subspan(batch.size());
    }
    ID3D11Buffer *none=nullptr;
    ctx->PSSetConstantBuffers(1,1,&none);
    ctx->OMSetBlendState(nullptr,nullptr,0xffffffff);
    ctx->OMSetDepthStencilState(depthOn.Get(),0);
}

void Renderer::DrawShards(std::span<const MapShard> shards,bool plate)
{
    constexpr UINT capacity=MapShard::Limit*MapShard::MaxEdges*168;
    auto &v=shardVertices;
    v.clear();
    v.reserve(capacity);
    auto tri=[&](V3 a,V3 b,V3 c,Color color) {
        v.insert(v.end(),{{a,up,color},{b,up,color},{c,up,color}});
    };
    auto band=[&](V3 a,V3 b,V3 c,V3 d,Color top,Color bottom) {
        v.insert(v.end(),{{a,up,top},{b,up,top},{c,up,bottom},
                          {c,up,bottom},{b,up,top},{d,up,bottom}});
    };
    // A newly exposed face is lit from inside the cut. It should not
    // inherit the ground's dark screen of grid lines on every side.
    const auto saved=domain;
    auto tint=[&](uint32_t material,uint32_t lit) {
        auto c=Color::Hex(material),d=Color::Hex(lit);
        return Color{std::lerp(c.r,d.r,saved[3]),std::lerp(c.g,d.g,saved[3]),std::lerp(c.b,d.b,saved[3])};
    };
    const Color dark=tint(plate ? 0x242e40 : 0x40222a,0x160913);
    const Color lip=tint(plate ? 0x546278 : 0x648329,0x55121a);
    const Color rock=tint(plate ? 0x8295ab : 0xae6b43,0xbb3e28);
    for(const auto &s:shards) {
        const V3 p=s.home+up*s.Offset();
        const Color cap=tint(plate ? 0x8d9bad : 0xa0cd3b,0x7e2524);
        const float burn=std::exp(-5*s.phase);
        const Color flash{.94f,.21f+.73f*burn,.073f+.75f*burn};
        // Break the repetitive vertical silhouette with torn strata, not
        // a row of identical blocks. Leave the walkable surface untouched.
        auto grain=[&](int i) { return .5f+.5f*std::sin(s.seed*.193f+i*3.86f); };
        auto layer=[&](int i) {
            const float t=grain(i);
            return p+s.rim[i]*(1.f+(.11f*t-.042f)*s.phase)-up*(s.depth*(.26f+.47f*t));
        };
        const int fault=s.seed%s.edges;
        const V3 crack=p+up*.014f;
        const V3 lipA=crack+Lerp(s.rim[fault],s.rim[(fault+1)%s.edges],.35f);
        const V3 lipB=crack+s.rim[(fault+s.edges/2)%s.edges]*.84f;
        const V3 bend=Lerp(lipA,lipB,.43f)+s.rim[(fault+2)%s.edges]*.19f;
        const V3 thin=Normalize(Cross(up,lipB-lipA))*.039f;
        tri(lipA,bend-thin,bend+thin,dark);
        tri(bend-thin,bend+thin,lipB,dark);
        tri(bend,bend+thin,crack+s.rim[(fault+2)%s.edges]*.8f,dark);
        for(int i=0;i<s.edges;++i) {
            const int next=(i+1)%s.edges;
            const V3 a=s.rim[i],b=s.rim[next];
            const V3 lo=s.home-up*s.depth,base=p-up*s.depth;
            const float sun=.67f+.28f*(s.normal[i].x-.54f*s.normal[i].z);
            const Color soil{rock.r*sun,rock.g*sun,rock.b*sun};
            // Inward cut walls, with a narrow hot rim. A cut through a
            // suspended ledge has no false floor underneath it.
            band(s.home+a,s.home+b,lo+a,lo+b,soil,dark);
            if(s.home.y<=s.depth+.001f) tri(lo,lo+a,lo+b,dark);
            const V3 edge=s.home+up*.012f;
            band(edge+a,edge+b,edge+a*1.045f,edge+b*1.045f,flash,dark);
            const V3 middle=layer(i),other=layer(next);
            const V3 normal=s.normal[i],tangent=Normalize(b-a);
            const V3 topA=p+a-up*(.11f+.09f*std::abs(std::sin(s.seed+i*2.7f)));
            const V3 topB=p+b-up*(.11f+.09f*std::abs(std::sin(s.seed+next*2.7f)));
            const Color stone{soil.r*.71f,soil.g*.57f,soil.b*.66f};
            const Color shale{soil.r*.51f,soil.g*.42f,soil.b*.55f};
            const Color clay{soil.r*1.08f,soil.g*1.16f,soil.b*1.11f};
            tri(p,p+a,p+b,cap);
            band(p+a,p+b,p+a-up*.029f,p+b-up*.029f,flash,cap);
            band(p+a-up*.029f,p+b-up*.029f,topA,topB,cap,lip);
            // Expose the bedding at an angle. Vary the width and colour
            // across a single broken face, not a stripe around every edge.
            const V3 seamA=middle+up*(.018f+.13f*grain(i+3));
            const V3 seamB=other+up*(.018f+.13f*grain(next+3));
            const V3 ridge=Lerp(seamA,seamB,.24f+.51f*grain(i+5))+normal*(.115f*s.phase)
                         +up*(.21f*grain(i+2));
            tri(topA,topB,ridge,soil);
            tri(topA,seamA,ridge,grain(i)>.6f ? clay : stone);
            tri(topB,seamB,ridge,grain(next)>.5f ? stone : soil);
            tri(seamA,seamB,ridge,clay);
            band(seamA,seamB,middle,other,shale,dark);
            tri(middle,other,base+b,stone);
            tri(middle,base+a,base+b,shale);
            tri(base,base+a,base+b,dark);
            const int count=std::clamp(int(Len(a-b)*1.65f),2,6);
            for(int j=0;j<count;++j) {
                const float f=.5f+.5f*std::sin(s.seed*.22f+i*43.71f+j*5.2f);
                const V3 left=Lerp(topA,topB,float(j)/count);
                const V3 right=Lerp(topA,topB,float(j+1)/count);
                const V3 root=Lerp(left,right,.19f+.63f*f)-up*(.07f+.44f*f)+normal*(.055f*s.phase);
                tri(left,right,root,j%2 ? stone : lip);
                const V3 tooth=Lerp(base+a,base+b,(j+.23f+f*.5f)/count)
                    -up*((.13f+f*f*.62f)*s.phase);
                const V3 l=Lerp(base+a,base+b,float(j)/count),r=Lerp(base+a,base+b,float(j+1)/count);
                const V3 chip=Lerp(l,r,.59f)+normal*(.17f*s.phase)+up*.2f;
                tri(l,chip,tooth,stone);
                tri(r,chip,tooth,dark);
                tri(l,r,tooth,dark);
            }
            // Cracks taper across layers of rock. Small chips scatter as
            // the cut opens, then settle into the same edge on its return.
            if(i==fault || i==(fault+2)%s.edges) {
                const V3 at=base+Lerp(a,b,.35f)+normal*.014f;
                const V3 kink=Lerp(middle,other,.46f)+normal*.019f;
                const V3 tip=Lerp(kink,Lerp(topA,topB,.13f),.54f);
                tri(at,at+tangent*.045f,kink,flash);
                tri(kink,kink-tangent*.033f,tip,flash);
            }
            for(int j=0;j<2;++j) {
                const float phase=s.seed+i*2.71f+j*5.f;
                const float w=(.078f+.045f*std::sin(phase))*s.phase;
                const V3 q=base+Lerp(a,b,.22f+j*.52f)+normal*(s.phase*(.42f+.25f*std::sin(phase)))+
                           up*(.29f*std::cos(phase+time_*1.6f)-.24f*j);
                tri(q-up*w*1.7f,q+tangent*w,q+normal*w,soil);
                tri(q-up*w*1.7f,q-tangent*w,q+normal*w,dark);
                tri(q+up*w,q+tangent*w,q-tangent*w,flash);
            }
        }
    }
    if(v.empty() || !Upload(dev.Get(),ctx.Get(),shardBatch.vertices,D3D11_BIND_VERTEX_BUFFER,
                           capacity*sizeof(Vertex),v.data(),v.size()*sizeof(Vertex))) return;
    shardBatch.count=UINT(v.size());
    Domain();
    Draw(shardBatch,M4::Identity(),{},0,Paint::Flat);
    domain=saved;
}

} // namespace tee
