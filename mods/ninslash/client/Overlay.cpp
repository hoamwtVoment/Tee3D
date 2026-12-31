#include "Renderer.h"
#include "GlyphSet.h"

namespace ninslash {
namespace {
// Windows rasterizes a single high-resolution instance of each glyph. A
// two-pass signed field preserves the outline and baseline across resizes.
// Only bake the glyphs the client actually uses. Index both measurement and
// drawing by Unicode character, never by the byte length of a UTF-8 label.
struct Alphabet {
    std::array<wchar_t,96+UiCharacters.size()> chars{};
    int count{96};
    constexpr Alphabet() {
        for(int j=0;j<96;++j) chars[j]=wchar_t(32+j);
        bool seen[65536]{};
        for(wchar_t c:UiCharacters) {
            if(!seen[c]) chars[count++]=c;
            seen[c]=true;
        }
    }
};
constexpr Alphabet letters;
constexpr int Cell = 112, Cols = 24, Rows = (letters.count+288+Cols-1)/Cols, Pad = 16;
constexpr int AtlasW = Cell*Cols, AtlasH = Cell*Rows;

std::vector<uint8_t> DistanceField(const uint8_t *rgba,int w=AtlasW,int h=AtlasH)
{
    const int count = w*h;
    std::vector<float> sdf(count);
    std::vector<uint8_t> result(count);
    for(int i=0;i<count;++i) {
        const float a = float(rgba[4*i]) / 255;
        result[i] = (a>=.5f);
        sdf[i] = (a==0.f || a==1.f) ? 16.f : std::abs(a-.5f);
    }
    auto step = [&](int i, int j, float len) {
        const float dist = result[i]==result[j] ? sdf[j]+len : len*.5f;
        sdf[i] = std::min(sdf[i],dist);
    };
    for(int dir : {1,-1}) {
        const int startX = dir>0 ? 1 : w-2;
        const int startY = dir>0 ? 1 : h-2;
        for(int y=startY; y>0 && y<h-1; y+=dir) {
            for(int x=startX; x>0 && x<w-1; x+=dir) {
                const int i = y*w+x;
                step(i,i-dir,1);
                step(i,i-dir*w,1);
                step(i,i-dir*w-1,1.4142136f);
                step(i,i-dir*w+1,1.4142136f);
            }
        }
    }
    for(int i=0;i<count;++i) {
        const float d = result[i] ? sdf[i] : -sdf[i];
        result[i] = uint8_t(std::clamp(128.f + d*8.f,0.f,255.f));
    }
    return result;
}
Color Rgba(const float *c) { return {c[0],c[1],c[2],c[3]}; }
int NextGlyph(std::string_view &text)
{
    const unsigned char first=text.front();
    text.remove_prefix(1);
    if(first>=32 && first<127) return first-32;
    constexpr int fallback='?'-32;
    if(first<0xc2 || first>=0xf5) return fallback;
    int n=first<0xe0 ? 1 : first<0xf0 ? 2 : 3;
    unsigned code=first & (0x3f >> n);
    while(n--) {
        if(text.empty() || (text.front()&0xc0)!=0x80) return fallback;
        code=(code<<6) | (text.front()&0x3f);
        text.remove_prefix(1);
    }
    for(int i=96;i<letters.count;++i)
        if(letters.chars[i]==code) return i;
    return code>127 && code<=0xffff ? -int(code) : fallback;
}
}

HRESULT Renderer::CreateFontAtlas()
{
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = AtlasW;
    info.bmiHeader.biHeight = -AtlasH;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void *pixels = nullptr;
    HDC dc = CreateCompatibleDC(nullptr);
    if(!dc) return E_FAIL;
    HBITMAP dib = CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
    HFONT face = CreateFontW(76,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,FF_DONTCARE,L"Segoe UI");
    HFONT cjk = CreateFontW(76,0,0,0,FW_MEDIUM,FALSE,FALSE,FALSE,GB2312_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,FF_DONTCARE,L"Microsoft YaHei UI");
    HRESULT hr = E_FAIL;
    if(dib && face && pixels) {
        HGDIOBJ oldBmp = SelectObject(dc,dib);
        HGDIOBJ oldFont = SelectObject(dc,face);
        std::memset(pixels,0,AtlasW*AtlasH*4);
        SetBkMode(dc,TRANSPARENT);
        SetTextColor(dc,RGB(255,255,255));
        TEXTMETRICW metrics{};
        GetTextMetricsW(dc,&metrics);
        glyphHeight = float(std::max(1L,metrics.tmHeight));
        glyphWidth = float(Cell)/glyphHeight;
        glyphPad = float(Pad)/glyphHeight;
        cachedLetters.clear();
        glyphs.resize(Cols*Rows);
        for(int j=0;j<letters.count;++j) {
            if(j==96 && cjk) SelectObject(dc,cjk);
            const int x = (j%Cols)*Cell, y = (j/Cols)*Cell;
            const wchar_t ch = letters.chars[j];
            SIZE size{};
            GetTextExtentPoint32W(dc,&ch,1,&size);
            glyphs[j] = {size.cx/glyphHeight,float(x)/AtlasW,float(y)/AtlasH};
            TextOutW(dc,x+Pad,y+Pad,&ch,1);
        }
        GdiFlush();
        auto field = DistanceField(static_cast<const uint8_t*>(pixels));
        hr = UploadTexture(AtlasW,AtlasH,DXGI_FORMAT_R8_UNORM,field.data(),AtlasW,font);
        SelectObject(dc,oldFont);
        SelectObject(dc,oldBmp);
    }
    if(face) DeleteObject(face);
    if(cjk) DeleteObject(cjk);
    if(dib) DeleteObject(dib);
    DeleteDC(dc);
    return hr;
}

void Renderer::UiQuad(Shader shader, ID3D11ShaderResourceView *texture, float x, float y,
                      float w, float h, Color color, V3 params, const std::array<float,4> &uv)
{
    if(w<=0 || h<=0 || color.a<=0) return;
    if(uiRuns.empty() || uiRuns.back().shader!=shader || uiRuns.back().texture!=texture)
        uiRuns.push_back({shader,texture,UINT(uiVertices.size()),0});
    const float x0 = x*2/width-1, x1 = (x+w)*2/width-1;
    const float y0 = 1-y*2/height, y1 = 1-(y+h)*2/height;
    const Vertex v[] = {
        {{x0,y0,0},params,color,uv[0],uv[1]}, {{x1,y0,0},params,color,uv[2],uv[1]},
        {{x1,y1,0},params,color,uv[2],uv[3]}, {{x0,y1,0},params,color,uv[0],uv[3]}
    };
    for(int k : {0,1,2,0,2,3}) uiVertices.push_back(v[k]);
    uiRuns.back().count += 6;
}

void Renderer::HudLine(float x,float y,float dx,float dy,float thickness,Color tint)
{
    const float length=std::hypot(dx,dy);
    if(length<.01f || tint.a<=0 || thickness<=0) return;
    const auto start=uiVertices.size();
    UiQuad(Shader::Round,nullptr,0,0,length,thickness,tint,
           {length*.5f,thickness*.5f,thickness*.5f},{0,0,1,1});
    for(size_t i=start;i<uiVertices.size();i++) {
        auto &v=uiVertices[i];
        const float offset=(v.v-.5f)*thickness/length;
        v.position={(x+v.u*dx-offset*dy)*2/width-1,1-(y+v.u*dy+offset*dx)*2/height,0};
    }
}

void Renderer::HurtEdges(float amount)
{
    if(amount<=0) return;
    const float w=float(width),h=float(height),band=h*.095f;
    auto strip=[&](float x,float y,float sx,float sy,bool vertical,bool reverse) {
        const auto start=uiVertices.size();
        UiQuad(Shader::Round,nullptr,x,y,sx,sy,Color::Hex(0xf03127,.38f*amount),
               {sx*.5f,sy*.5f,0},{0,0,1,1});
        for(size_t i=start;i<uiVertices.size();i++) {
            auto &v=uiVertices[i];
            if(((vertical ? v.v : v.u)>.5f)!=reverse) v.color.a=0;
        }
    };
    strip(0,0,w,band,true,false);
    strip(0,h-band,w,band,true,true);
    strip(0,0,band,h,false,false);
    strip(w-band,0,band,h,false,true);
}

void Renderer::MenuShade()
{
    const float w=width*.68f,h=float(height);
    const auto start=uiVertices.size();
    UiQuad(Shader::Round,nullptr,0,0,w,h,Color::Hex(0x07172e,.99f),{w*.5f,h*.5f,0},{0,0,1,1});
    for(int i:{1,2,4}) uiVertices[start+i].color.a=0;
}

void Renderer::Rect(float x, float y, float w, float h, float r, float g, float b, float a)
{
    float color[]{r,g,b,a};
    RoundRect(x,y,w,h,0,color);
}

void Renderer::RoundRect(float x, float y, float w, float h, float radius, const float color[4])
{
    const float r = std::min(radius,.5f*std::min(w,h));
    UiQuad(Shader::Round,nullptr,x,y,w,h,Rgba(color),{w*.5f,h*.5f,r},{0,0,1,1});
}

void Renderer::SpriteUI(const Texture &tex, float x, float y, float w, float h,
                        float u0, float v0, float u1, float v1, const float color[4])
{
    UiQuad(Shader::Sprite,tex.srv.Get(),x,y,w,h,Rgba(color),{},{u0,v0,u1,v1});
}

// Chat can contain characters not present in the compiled menu. Populate
// reserved atlas cells on first use, without building a full CJK texture.
int Renderer::ChatGlyph(wchar_t ch)
{
    const auto found=cachedLetters.find(ch);
    if(found!=cachedLetters.npos) return letters.count+int(found);
    const int i=letters.count+int(cachedLetters.size());
    if(i>=int(glyphs.size())) return '?'-32;
    BITMAPINFO bi{};
    bi.bmiHeader={sizeof(BITMAPINFOHEADER),Cell,-Cell,1,32,BI_RGB};
    HDC dc=CreateCompatibleDC(nullptr);
    void *pixels=nullptr;
    HBITMAP bitmap=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&pixels,nullptr,0);
    HFONT face=CreateFontW(76,0,0,0,FW_MEDIUM,0,0,0,GB2312_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,FF_DONTCARE,L"Microsoft YaHei UI");
    if(dc && bitmap && pixels && face) {
        auto oldBitmap=SelectObject(dc,bitmap);
        auto oldFace=SelectObject(dc,face);
        std::memset(pixels,0,Cell*Cell*4);
        SetBkMode(dc,TRANSPARENT);
        SetTextColor(dc,RGB(255,255,255));
        TextOutW(dc,Pad,Pad,&ch,1);
        GdiFlush();
        const auto sdf=DistanceField(static_cast<const uint8_t*>(pixels),Cell,Cell);
        const UINT x=(i%Cols)*Cell,y=(i/Cols)*Cell;
        const D3D11_BOX area{x,y,0,x+Cell,y+Cell,1};
        ComPtr<ID3D11Resource> texture;
        font.srv->GetResource(&texture);
        ctx->UpdateSubresource(texture.Get(),0,&area,sdf.data(),Cell,0);
        glyphs[i]={glyphs[96].advance,float(x)/AtlasW,float(y)/AtlasH};
        cachedLetters+=ch;
        SelectObject(dc,oldFace);
        SelectObject(dc,oldBitmap);
    }
    if(face) DeleteObject(face);
    if(bitmap) DeleteObject(bitmap);
    if(dc) DeleteDC(dc);
    return i<letters.count+int(cachedLetters.size()) ? i : '?'-32;
}

float Renderer::MeasureText(std::string_view text, float size) const
{
    float widthPx = 0;
    if(!glyphs.empty())
        while(!text.empty()) {
            const int index=NextGlyph(text);
            widthPx+=glyphs[index<0 ? 96 : index].advance*size;
        }
    return widthPx;
}

void Renderer::Label(float x, float y, float size, std::string_view text,
                     const float color[4], float outline)
{
    if(glyphs.empty()) return;
    while(!text.empty()) {
        int index=NextGlyph(text);
        if(index<0) index=ChatGlyph(wchar_t(-index));
        const Glyph &g = glyphs[index];
        if(index!=0) {
            UiQuad(Shader::Font,font.srv.Get(),x-glyphPad*size,y-glyphPad*size,
                   glyphWidth*size,glyphWidth*size,Rgba(color),{outline,0,0},
                   {g.u,g.v,g.u+1.f/Cols,g.v+1.f/Rows});
        }
        x += g.advance*size;
    }
}

void Renderer::FlushUI()
{
    if(uiVertices.empty()) return;
    // Preserve submission order across sprites and type. A single discard-map
    // covers the whole HUD, even when the scoreboard is visible.
    const UINT count = UINT(uiVertices.size());
    if(count>uiCapacity) {
        D3D11_BUFFER_DESC bd{};
        bd.Usage = D3D11_USAGE_DYNAMIC;
        bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        const UINT capacity = std::max(1024u,count*2);
        bd.ByteWidth = capacity*UINT(sizeof(Vertex));
        ComPtr<ID3D11Buffer> buffer;
        if(SUCCEEDED(dev->CreateBuffer(&bd,nullptr,&buffer))) {
            uiVB = std::move(buffer);
            uiCapacity = capacity;
        }
    }
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if(uiCapacity>=count && SUCCEEDED(ctx->Map(uiVB.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&mapped))) {
        std::memcpy(mapped.pData,uiVertices.data(),uiVertices.size()*sizeof(Vertex));
        ctx->Unmap(uiVB.Get(),0);
        constexpr UINT stride = sizeof(Vertex), offset = 0;
        ctx->IASetVertexBuffers(0,1,uiVB.GetAddressOf(),&stride,&offset);
        ctx->VSSetShader(vsUI.Get(),nullptr,0);
        ctx->OMSetDepthStencilState(depthOff.Get(),0);
        ctx->OMSetBlendState(blend.Get(),nullptr,0xffffffff);
        for(const UiRun &run : uiRuns) {
            Use(run.shader);
            SetTexture(run.texture);
            ctx->Draw(run.count,run.offset);
        }
        SetTexture(nullptr);
    }
    uiVertices.clear();
    uiRuns.clear();
    if(cachedLetters.size()>220) cachedLetters.clear();
}
} // namespace ninslash
