#pragma once

#include "GameTypes.h"
#include "assets/AssetPack.h"
#include <filesystem>
#include <span>
#include <wrl/client.h>

namespace tee {
using Microsoft::WRL::ComPtr;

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
    ComPtr<ID3D11Buffer> vertices;
    UINT count{};
};

struct Texture {
    ComPtr<ID3D11ShaderResourceView> srv;
    int width{}, height{};
};

enum class Paint { Toon, Flat, Bark, Handle, Satin, Laser, Fireball, Smoke, Wave, Temple };
enum class Decal { Shadow, Spawn, Glint, Spark, Halo, Ring, Ray, Slash };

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
    Mesh sphere, drum, stick, block, puff, spike;
    Mesh chainLink, hookTip, landscape;
    Mesh sanctuary, bones, maw, jaw, ribs;
    HRESULT CreateMesh(Mesh &mesh, std::span<const Vertex> vertices);
    Texture teeSkin, gameAtlas, emoteAtlas;
    std::filesystem::path resourceRoot;
    std::string error;

    HRESULT Init(HWND hwnd, int w, int h, bool software = false);
    HRESULT Resize(int w, int h);
    void Shutdown();
    void View(V3 from, V3 to, V3 up={0,1,0});
    void ActorOpacity(float amount) { actorAlpha=amount; }
    void Begin(float time);
    void DrawBackdrop(bool plate=true);
    void CutTerrain(std::span<const struct MapShard> shards);
    void DrawShards(std::span<const struct MapShard> shards,bool plate);
    void DrawCuts(std::span<const Vertex> cuts);
    std::vector<Vertex> cutVertices;
    void InkVeil(float age,bool foreground=false);
    void Domain(V3 center={},float strength=0) { domain={center.x,center.y,center.z,strength}; }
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
    enum class Shader { Solid, Sky, Plate, Sprite, Decal, Font, Round, Veil, Count };
    struct UiRun {
        Shader shader;
        ID3D11ShaderResourceView *texture;
        UINT offset{}, count{};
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
        std::array<float,4> domain{};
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
    HRESULT UploadTexture(UINT w, UINT h, DXGI_FORMAT format, const uint8_t *data,
                          UINT stride, Texture &out);
    HRESULT CreateTargets();
    void Resolve();
    void Bind(const Mesh &mesh);
    void SetTexture(ID3D11ShaderResourceView *texture);
    void Use(Shader shader);
    void SetConstants(const M4 &world, Color color, float x = 0, float y = 0,
                      float z = 0, float w = 0, const std::array<float,4> &uv = {0,0,1,1});
    void UiQuad(Shader shader, ID3D11ShaderResourceView *texture, float x, float y,
                float w, float h, Color color, V3 params, const std::array<float,4> &uv);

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
    ComPtr<ID3D11Buffer> cutPlanes;
    Mesh shardBatch,cutBatch;
    std::vector<Vertex> shardVertices;
    ComPtr<ID3D11VertexShader> vs, vsUI, vsSky;
    std::array<ComPtr<ID3D11PixelShader>, size_t(Shader::Count)> shaders;
    ComPtr<ID3D11InputLayout> layout;
    ComPtr<ID3D11SamplerState> sampler;
    Mesh quad;
    Texture font;
    std::vector<Glyph> glyphs;
    std::wstring cachedLetters;
    float glyphHeight{}, glyphPad{}, glyphWidth{};
    UINT uiCapacity{}, samples{1};
    float time_{};
    std::array<float,4> domain{};
    float actorAlpha{1.f};
    bool comInitialized{};
    std::vector<Vertex> uiVertices;
    std::vector<UiRun> uiRuns;
};
} // namespace tee
