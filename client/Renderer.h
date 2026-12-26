#pragma once

#include "GameTypes.h"
#include "assets/AssetPack.h"
#include <filesystem>
#include <span>
#include "Window.h"
#ifdef _WIN32
#include <wrl/client.h>
#endif

namespace tee {
#ifdef _WIN32
using Microsoft::WRL::ComPtr;
using TextureView=ID3D11ShaderResourceView *;
#else
using HRESULT=int;
constexpr int S_OK=0, E_FAIL=-1;
inline bool SUCCEEDED(int result) { return result>=0; }
inline bool FAILED(int result) { return result<0; }
using TextureView=unsigned;
struct GlBuffer;
#endif

struct Color {
    float r{1}, g{1}, b{1}, a{1};
    static constexpr Color Hex(uint32_t rgb, float alpha = 1) {
        return {float((rgb >> 16) & 255) / 255, float((rgb >> 8) & 255) / 255,
                float(rgb & 255) / 255, alpha};
    }
};

struct Vertex {
    V3 position, normal;
    Color color;
    float u{}, v{};
};

struct Mesh {
#ifdef _WIN32
    ComPtr<ID3D11Buffer> vertices;
#else
    std::shared_ptr<GlBuffer> vertices;
#endif
    unsigned count{};
};

struct Texture {
#ifdef _WIN32
    ComPtr<ID3D11ShaderResourceView> srv;
    TextureView View() const { return srv.Get(); }
#else
    unsigned srv{};
    TextureView View() const { return srv; }
#endif
    int width{}, height{};
};

enum class Paint { Toon, Flat, Bark, Handle, Satin, Laser, Fireball, Smoke, Wave };
enum class Decal { Shadow, Spawn, Glint, Spark, Halo, Ring, Ray };

// D3D objects are owned by the renderer, not the simulation. World meshes use
// positive scales and outward-facing triangles so the ink pass can expand just
// their back faces. Translucent decals never write to the depth buffer.
class Renderer {
public:
    Renderer() = default;
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    int width{1280}, height{720};
    float fovDegrees{56};
    void SetFov(float degrees);
    bool ready{};
    M4 view{}, proj{};
    V3 cameraRight{1,0,0}, cameraUp{0,1,0}, cameraForward{0,0,-1}, eye{};
    Mesh sphere, drum, stick, block, puff, spike, ninjaHood, ninjaBlade;
    Mesh chainLink, hookTip, landscape;
    int landscapeId{-1};
    HRESULT CreateMesh(Mesh &mesh, std::span<const Vertex> vertices);
    Texture teeSkin, gameAtlas, emoteAtlas;
    std::filesystem::path resourceRoot;
    std::string error;

    HRESULT Init(NativeWindow hwnd, int w, int h, bool software = false);
    HRESULT Resize(int w, int h);
    void Shutdown();
    void View(V3 from, V3 to, V3 up={0,1,0});
    void ActorOpacity(float amount) { actorAlpha=amount; }
    void Begin(float time);
    void DrawBackdrop(bool plate=true);
    void ClearDepth();
    void Present(bool vsync = true);
    HRESULT SaveFrame(const std::filesystem::path &path);

    void Draw(const Mesh &mesh, const M4 &world, Color color, float ink = 0,
              Paint paint = Paint::Toon);
    void Sprite(const Texture &tex, V3 center, V3 across, V3 up,
                const std::array<float,4> &uv, Color tint = {}, bool translucent = false);
    void Mark(Decal kind, V3 center, V3 across, V3 up, Color color, float param = 0);
    void Shadow(V3 center, float rx, float rz, float opacity, float softness = .63f);

    void Rect(float x, float y, float w, float h, float r, float g, float b, float a = 1);
    void RoundRect(float x, float y, float w, float h, float radius, const float color[4]);
    void SpriteUI(const Texture &tex, float x, float y, float w, float h,
                  float u0, float v0, float u1, float v1, const float color[4]);
    float MeasureText(std::string_view text, float size) const;
    void Label(float x, float y, float size, std::string_view text, const float color[4], float outline = 0);
    void FlushUI();

private:
    enum class Shader { Solid, Sky, Plate, Sprite, Decal, Font, Round, Count };
    struct UiRun {
        Shader shader;
        TextureView texture;
        unsigned offset{}, count{};
    };
    struct Glyph {
        float advance{}, u{}, v{};
    };
    struct Constants {
        M4 mvp{}, world{}, normal{};
        Color tint;
        float eyeTime[4]{};
        float params[4]{};
        float uv[4]{0,0,1,1};
        float screen[4]{};
    };

    HRESULT CreateStates();
    HRESULT CreatePrograms();
    HRESULT CreateGeometry();
    HRESULT CreateHookGeometry();
    HRESULT LoadAssets();
    HRESULT LoadTexture(const std::filesystem::path &path, Texture &out);
    HRESULT CreateFontAtlas();
    int ChatGlyph(wchar_t ch);
    HRESULT CreateEmoteAtlas();
#ifndef _WIN32
    HRESULT UploadTexture(unsigned w,unsigned h,bool single,const uint8_t *data,Texture &out);
#else
    HRESULT UploadTexture(UINT w, UINT h, DXGI_FORMAT format, const uint8_t *data,
                          UINT stride, Texture &out);
    HRESULT CreateTargets();
    void Resolve();
#endif
    void Bind(const Mesh &mesh);
    void SetTexture(TextureView texture);
    void Use(Shader shader);
    void SetConstants(const M4 &world, Color color, float x = 0, float y = 0,
                      float z = 0, float w = 0, const std::array<float,4> &uv = {0,0,1,1});
    void UiQuad(Shader shader, TextureView texture, float x, float y,
                float w, float h, Color color, V3 params, const std::array<float,4> &uv);

#ifndef _WIN32
    NativeWindow window{};
    void *context{};
    std::array<unsigned,size_t(Shader::Count)> programs{};
    unsigned spriteUI{},vao{},cb{},uiVB{};
    std::vector<unsigned> textures;
#else
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<IDXGISwapChain> swap;
    ComPtr<ID3D11Texture2D> backbuffer, colorTarget;
    ComPtr<ID3D11RenderTargetView> rtv;
    ComPtr<ID3D11DepthStencilView> dsv;
    ComPtr<ID3D11DepthStencilState> depthOn, depthRead, depthOff;
    ComPtr<ID3D11BlendState> blend, coverage;
    ComPtr<ID3D11RasterizerState> raster, inkRaster;
    ComPtr<ID3D11Buffer> cb, uiVB;
    ComPtr<ID3D11VertexShader> vs, vsUI, vsSky;
    std::array<ComPtr<ID3D11PixelShader>, size_t(Shader::Count)> shaders;
    ComPtr<ID3D11InputLayout> layout;
    ComPtr<ID3D11SamplerState> sampler;
#endif
    Mesh quad;
    Texture font;
    std::vector<Glyph> glyphs;
    std::wstring cachedLetters;
    float glyphHeight{}, glyphPad{}, glyphWidth{};
    unsigned uiCapacity{}, samples{1};
    float time_{};
    float actorAlpha{1.f};
    bool comInitialized{};
    std::vector<Vertex> uiVertices;
    std::vector<UiRun> uiRuns;
};
} // namespace tee
