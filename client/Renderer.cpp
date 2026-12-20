#include "Renderer.h"
#include "Shaders.h"
#include "Backdrop.h"
#include "ShrineShader.h"

#include <cstddef>

namespace tee {
namespace {
constexpr DXGI_FORMAT kTargetFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
constexpr DXGI_FORMAT kDepthFormat = DXGI_FORMAT_D24_UNORM_S8_UINT;
}

#define CHECK_HR(call) do { const HRESULT result_ = (call); if(FAILED(result_)) return result_; } while(false)

Renderer::~Renderer() { Shutdown(); }

HRESULT Renderer::Init(HWND hwnd, int w, int h, bool software)
{
    width = w;
    height = h;
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    comInitialized = SUCCEEDED(com);
    if(!comInitialized && com != RPC_E_CHANGED_MODE)
        return com;

    DXGI_SWAP_CHAIN_DESC sc{};
    sc.BufferCount = 2;
    sc.BufferDesc.Width = w;
    sc.BufferDesc.Height = h;
    sc.BufferDesc.Format = kTargetFormat;
    sc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sc.OutputWindow = hwnd;
    sc.SampleDesc.Count = 1;
    sc.Windowed = TRUE;
    sc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    auto create = [&](D3D_DRIVER_TYPE driver) {
        return D3D11CreateDeviceAndSwapChain(nullptr,driver,nullptr,0,nullptr,0,
            D3D11_SDK_VERSION,&sc,&swap,&dev,nullptr,&ctx);
    };
    if(software || FAILED(create(D3D_DRIVER_TYPE_HARDWARE)))
        CHECK_HR(create(D3D_DRIVER_TYPE_WARP));
    // Don't let the driver queue several old camera poses before present.
    ComPtr<IDXGIDevice1> display;
    if(SUCCEEDED(dev.As(&display))) display->SetMaximumFrameLatency(1);

    // Render the world into a multisampled offscreen target, but keep the
    // swap chain single-sample. A 1x fallback is valid on lower feature levels.
    for(UINT count : {4u,2u}) {
        UINT rgb = 0, z = 0;
        dev->CheckMultisampleQualityLevels(kTargetFormat,count,&rgb);
        dev->CheckMultisampleQualityLevels(kDepthFormat,count,&z);
        if(rgb && z) {
            samples = count;
            break;
        }
    }

    CHECK_HR(CreateStates());
    CHECK_HR(CreatePrograms());
    CHECK_HR(CreateGeometry());
    CHECK_HR(LoadAssets());
    CHECK_HR(CreateFontAtlas());
    CHECK_HR(CreateEmoteAtlas());
    CHECK_HR(CreateTargets());
    ready = true;
    return S_OK;
}

HRESULT Renderer::CreatePrograms()
{
    const std::string source = std::string(kShader) + kBackdropShader + kShrineShader;
    auto compile = [&](const char *name, const char *model, ID3DBlob **out) {
        ComPtr<ID3DBlob> messages;
        HRESULT hr = D3DCompile(source.data(),source.size(),"Arena.hlsl",nullptr,nullptr,
            name,model,D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL2,
            0,out,&messages);
        if(FAILED(hr)) {
            error = std::string(name)+": ";
            if(messages) error += static_cast<const char*>(messages->GetBufferPointer());
            OutputDebugStringA(error.c_str());
        }
        return hr;
    };
    auto vertex = [&](const char *name, ID3D11VertexShader **shader) -> HRESULT {
        ComPtr<ID3DBlob> code;
        CHECK_HR(compile(name,"vs_4_0",&code));
        CHECK_HR(dev->CreateVertexShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,shader));
        if(!layout) {
            const D3D11_INPUT_ELEMENT_DESC desc[] = {
                {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,offsetof(Vertex,position),D3D11_INPUT_PER_VERTEX_DATA,0},
                {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,offsetof(Vertex,normal),D3D11_INPUT_PER_VERTEX_DATA,0},
                {"COLOR",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,offsetof(Vertex,color),D3D11_INPUT_PER_VERTEX_DATA,0},
                {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,offsetof(Vertex,u),D3D11_INPUT_PER_VERTEX_DATA,0},
            };
            CHECK_HR(dev->CreateInputLayout(desc,UINT(std::size(desc)),code->GetBufferPointer(),
                     code->GetBufferSize(),&layout));
        }
        return S_OK;
    };
    CHECK_HR(vertex("VS",&vs));
    CHECK_HR(vertex("VSUI",&vsUI));
    CHECK_HR(vertex("VSSky",&vsSky));
    constexpr const char *names[] = {"PSSolid","PSSky","PSPlate","PSSprite","PSDecal","PSFont","PSRound","PSVeil"};
    static_assert(std::size(names)==size_t(Shader::Count));
    for(size_t i = 0; i < shaders.size(); ++i) {
        ComPtr<ID3DBlob> code;
        CHECK_HR(compile(names[i],"ps_4_0",&code));
        CHECK_HR(dev->CreatePixelShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&shaders[i]));
    }
    return S_OK;
}

HRESULT Renderer::CreateStates()
{
    static_assert(sizeof(Constants) % 16 == 0);
    D3D11_BUFFER_DESC buffer{};
    buffer.ByteWidth = sizeof(Constants);
    buffer.Usage = D3D11_USAGE_DYNAMIC;
    buffer.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    buffer.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    CHECK_HR(dev->CreateBuffer(&buffer,nullptr,&cb));

    D3D11_DEPTH_STENCIL_DESC dep{};
    dep.DepthEnable = TRUE;
    dep.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    dep.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    CHECK_HR(dev->CreateDepthStencilState(&dep,&depthOn));
    dep.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    CHECK_HR(dev->CreateDepthStencilState(&dep,&depthRead));
    dep.DepthEnable = FALSE;
    CHECK_HR(dev->CreateDepthStencilState(&dep,&depthOff));

    D3D11_BLEND_DESC bd{};
    auto &target = bd.RenderTarget[0];
    target.BlendEnable = TRUE;
    target.SrcBlend = D3D11_BLEND_SRC_ALPHA;
    target.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    target.BlendOp = D3D11_BLEND_OP_ADD;
    target.SrcBlendAlpha = D3D11_BLEND_ONE;
    target.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    target.BlendOpAlpha = D3D11_BLEND_OP_ADD;
    target.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    CHECK_HR(dev->CreateBlendState(&bd,&blend));
    target.BlendEnable = FALSE;
    bd.AlphaToCoverageEnable = TRUE;
    CHECK_HR(dev->CreateBlendState(&bd,&coverage));

    D3D11_RASTERIZER_DESC rd{};
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    rd.FrontCounterClockwise = TRUE;
    rd.DepthClipEnable = TRUE;
    rd.MultisampleEnable = TRUE;
    CHECK_HR(dev->CreateRasterizerState(&rd,&raster));
    rd.CullMode = D3D11_CULL_FRONT;
    CHECK_HR(dev->CreateRasterizerState(&rd,&inkRaster));

    D3D11_SAMPLER_DESC sm{};
    sm.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sm.AddressU = sm.AddressV = sm.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sm.MaxLOD = 4;
    CHECK_HR(dev->CreateSamplerState(&sm,&sampler));
    return S_OK;
}

HRESULT Renderer::CreateTargets()
{
    CHECK_HR(swap->GetBuffer(0,IID_PPV_ARGS(&backbuffer)));
    D3D11_TEXTURE2D_DESC td{};
    td.Width = width;
    td.Height = height;
    td.MipLevels = td.ArraySize = 1;
    td.Format = kTargetFormat;
    td.SampleDesc.Count = samples;
    td.BindFlags = D3D11_BIND_RENDER_TARGET;
    if(samples > 1)
        CHECK_HR(dev->CreateTexture2D(&td,nullptr,&colorTarget));
    else
        colorTarget = backbuffer;
    CHECK_HR(dev->CreateRenderTargetView(colorTarget.Get(),nullptr,&rtv));

    ComPtr<ID3D11Texture2D> depth;
    td.Format = kDepthFormat;
    td.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    CHECK_HR(dev->CreateTexture2D(&td,nullptr,&depth));
    CHECK_HR(dev->CreateDepthStencilView(depth.Get(),nullptr,&dsv));
    const D3D11_VIEWPORT viewport{0,0,float(width),float(height),0,1};
    ctx->RSSetViewports(1,&viewport);
    SetFov(fovDegrees);
    return S_OK;
}

HRESULT Renderer::Resize(int w, int h)
{
    if(!ready || w < 1 || h < 1 || (w == width && h == height))
        return S_FALSE;
    ctx->OMSetRenderTargets(0,nullptr,nullptr);
    rtv.Reset();
    dsv.Reset();
    colorTarget.Reset();
    backbuffer.Reset();
    ready = false;
    CHECK_HR(swap->ResizeBuffers(0,UINT(w),UINT(h),DXGI_FORMAT_UNKNOWN,0));
    width = w;
    height = h;
    CHECK_HR(CreateTargets());
    ready = true;
    return S_OK;
}

void Renderer::SetFov(float degrees)
{
    fovDegrees=std::clamp(degrees,45.f,105.f);
    proj=Perspective(fovDegrees*PI/180.f,float(width)/float(std::max(height,1)),.055f,650.f);
}

void Renderer::View(V3 from, V3 to, V3 up)
{
    eye = from;
    cameraForward = Normalize(to-from);
    cameraRight = Normalize(Cross(cameraForward,up));
    cameraUp = Cross(cameraRight,cameraForward);
    view = LookAt(from,to,up);
}

void Renderer::Begin(float time)
{
    time_ = time;
    Domain();
    const float sky[4] = {.8f,.9f,.98f,1};
    ctx->ClearRenderTargetView(rtv.Get(),sky);
    ClearDepth();
    ctx->OMSetRenderTargets(1,rtv.GetAddressOf(),dsv.Get());
    ctx->RSSetState(raster.Get());
    ctx->OMSetBlendState(nullptr,nullptr,0xffffffff);
    ctx->OMSetDepthStencilState(depthOn.Get(),0);
    ctx->IASetInputLayout(layout.Get());
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(vs.Get(),nullptr,0);
    ctx->VSSetConstantBuffers(0,1,cb.GetAddressOf());
    ctx->PSSetConstantBuffers(0,1,cb.GetAddressOf());
    ctx->PSSetSamplers(0,1,sampler.GetAddressOf());
}

void Renderer::ClearDepth()
{
    ctx->ClearDepthStencilView(dsv.Get(),D3D11_CLEAR_DEPTH|D3D11_CLEAR_STENCIL,1,0);
}

void Renderer::Bind(const Mesh &mesh)
{
    constexpr UINT stride = sizeof(Vertex), offset = 0;
    ctx->IASetVertexBuffers(0,1,mesh.vertices.GetAddressOf(),&stride,&offset);
}
void Renderer::Use(Shader shader)
{
    ctx->PSSetShader(shaders[size_t(shader)].Get(),nullptr,0);
}
void Renderer::SetTexture(ID3D11ShaderResourceView *texture)
{
    ctx->PSSetShaderResources(0,1,&texture);
}

void Renderer::SetConstants(const M4 &world, Color color, float x, float y, float z,
                            float w, const std::array<float,4> &uv)
{
    Constants sc{};
    sc.world = world;
    sc.mvp = Mul(view,proj);
    // Our transforms are rotation + per-axis scale. The inverse-transpose
    // normal basis is simply each axis divided by its squared length.
    for(int j = 0; j < 3; ++j) {
        const float* axis = world.m[j];
        const float sq = std::max(1.e-10f,LenSq({axis[0],axis[1],axis[2]}));
        for(int k = 0; k < 3; ++k)
            sc.normal.m[j][k] = axis[k]/sq;
    }
    sc.tint = color;
    sc.eyeTime[0] = eye.x; sc.eyeTime[1] = eye.y; sc.eyeTime[2] = eye.z; sc.eyeTime[3] = time_;
    sc.params[0] = x; sc.params[1] = y; sc.params[2] = z; sc.params[3] = w;
    std::copy(uv.begin(),uv.end(),sc.uv);
    sc.screen[0] = float(width);
    sc.screen[1] = float(height);
    sc.screen[2] = 2.f / (proj.m[1][1]*height);
    sc.domain=domain;
    D3D11_MAPPED_SUBRESOURCE map{};
    if(SUCCEEDED(ctx->Map(cb.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&map))) {
        std::memcpy(map.pData,&sc,sizeof(sc));
        ctx->Unmap(cb.Get(),0);
    }
}

void Renderer::InkVeil(float age,bool foreground)
{
    Bind(quad);
    ctx->OMSetDepthStencilState(depthOff.Get(),0);
    ctx->VSSetShader(vsSky.Get(),nullptr,0);
    Use(Shader::Veil);
    if(foreground) ctx->OMSetBlendState(blend.Get(),nullptr,0xffffffff);
    SetConstants(M4::Identity(),{},0,age,foreground ? 1.f : 0.f);
    ctx->Draw(quad.count,0);
    if(foreground) ctx->OMSetBlendState(nullptr,nullptr,0xffffffff);
    ctx->OMSetDepthStencilState(depthOn.Get(),0);
    ctx->VSSetShader(vs.Get(),nullptr,0);
}

void Renderer::DrawBackdrop(bool plate)
{
    Bind(quad);
    ctx->OMSetDepthStencilState(depthOff.Get(),0);
    ctx->VSSetShader(vsSky.Get(),nullptr,0);
    Use(Shader::Sky);
    SetConstants(Basis(cameraRight*(2/proj.m[0][0]),cameraUp*(2/proj.m[1][1]),-cameraForward,cameraForward),{});
    ctx->Draw(quad.count,0);

    ctx->OMSetDepthStencilState(depthOn.Get(),0);
    ctx->VSSetShader(vs.Get(),nullptr,0);
    if(!plate) return;
    Use(Shader::Plate);
    SetConstants(Basis({400,0,0},{0,0,-400},{0,1,0}),{});
    ctx->Draw(quad.count,0);
}

void Renderer::Draw(const Mesh &mesh, const M4 &world, Color color, float ink, Paint paint)
{
    Bind(mesh);
    Use(Shader::Solid);
    const bool ghost=actorAlpha<1;
    if(ghost) {
        color.a*=actorAlpha;
        ctx->OMSetBlendState(samples>1 ? coverage.Get() : blend.Get(),nullptr,0xffffffff);
    }
    if(ink>0) {
        ctx->RSSetState(inkRaster.Get());
        SetConstants(world,Color::Hex(0x12101a,actorAlpha),ink,float(Paint::Flat));
        ctx->Draw(mesh.count,0);
        ctx->RSSetState(raster.Get());
    }
    SetConstants(world,color,0,float(paint));
    if(paint==Paint::Wave) {
        ctx->OMSetDepthStencilState(depthRead.Get(),0);
        ctx->OMSetBlendState(blend.Get(),nullptr,0xffffffff);
    }
    ctx->Draw(mesh.count,0);
    if(ghost) ctx->OMSetBlendState(nullptr,nullptr,0xffffffff);
    if(paint==Paint::Wave) {
        ctx->OMSetDepthStencilState(depthOn.Get(),0);
        ctx->OMSetBlendState(nullptr,nullptr,0xffffffff);
    }
}

void Renderer::Sprite(const Texture &tex, V3 center, V3 across, V3 up,
                      const std::array<float,4> &uv, Color tint, bool translucent)
{
    if(!tex.srv) return;
    Bind(quad);
    Use(Shader::Sprite);
    SetTexture(tex.srv.Get());
    SetConstants(Basis(across,up,Normalize(Cross(across,up)),center),tint,0,0,0,0,uv);
    ctx->OMSetBlendState(translucent || samples==1 ? blend.Get() : coverage.Get(),nullptr,0xffffffff);
    if(translucent) ctx->OMSetDepthStencilState(depthRead.Get(),0);
    ctx->Draw(quad.count,0);
    ctx->OMSetBlendState(nullptr,nullptr,0xffffffff);
    if(translucent) ctx->OMSetDepthStencilState(depthOn.Get(),0);
}

void Renderer::Mark(Decal kind, V3 center, V3 across, V3 up, Color color, float param)
{
    Bind(quad);
    Use(Shader::Decal);
    SetConstants(Basis(across,up,Normalize(Cross(across,up)),center),color,0,0,float(kind),param);
    ctx->OMSetDepthStencilState(depthRead.Get(),0);
    ctx->OMSetBlendState(blend.Get(),nullptr,0xffffffff);
    ctx->Draw(quad.count,0);
    ctx->OMSetDepthStencilState(depthOn.Get(),0);
    ctx->OMSetBlendState(nullptr,nullptr,0xffffffff);
}

void Renderer::Shadow(V3 center, float rx, float rz, float opacity, float softness)
{
    Mark(Decal::Shadow,{center.x,center.y+.009f,center.z},{rx*2,0,0},{0,0,-rz*2},
         Color::Hex(0x192843,opacity),softness);
}

void Renderer::Resolve()
{
    if(samples > 1) ctx->ResolveSubresource(backbuffer.Get(),0,colorTarget.Get(),0,kTargetFormat);
}

void Renderer::Present(bool vsync)
{
    Resolve();
    swap->Present(vsync ? 1 : 0,0);
}

void Renderer::Shutdown()
{
    ready = false;
    if(ctx) ctx->ClearState();
    quad = {}; sphere = {}; drum = {}; stick = {}; block = {};
    puff = {}; spike = {};
    chainLink = {}; hookTip = {}; landscape = {};
    shardBatch={}; cutPlanes.Reset(); shardVertices.clear();
    cutBatch={}; cutVertices.clear();
    sanctuary={}; bones={}; maw={}; jaw={}; ribs={};
    font = {}; teeSkin = {}; gameAtlas = {}; emoteAtlas = {};
    uiVertices.clear();
    uiRuns.clear();
    uiCapacity = 0;
    for(auto &shader : shaders) shader.Reset();
    vs.Reset(); vsUI.Reset(); vsSky.Reset(); layout.Reset();
    cb.Reset(); uiVB.Reset(); sampler.Reset(); blend.Reset(); coverage.Reset();
    raster.Reset(); inkRaster.Reset(); depthOn.Reset(); depthRead.Reset(); depthOff.Reset();
    rtv.Reset(); dsv.Reset(); colorTarget.Reset(); backbuffer.Reset();
    swap.Reset(); ctx.Reset(); dev.Reset();
    if(comInitialized) {
        CoUninitialize();
        comInitialized = false;
    }
}
#undef CHECK_HR
} // namespace tee
