// Included by Overlay.cpp to share the same atlas layout and distance field as GDI.
namespace {
struct FontFaces {
    FT_Library library{};
    FT_Face latin{},cjk{};
    FontFaces()
    {
        if(FT_Init_FreeType(&library)) return;
        auto load=[&](FT_Face &face,const char *path) {
            if(!path || face || FT_New_Face(library,path,0,&face)) return;
            if(FT_Set_Pixel_Sizes(face,0,61)) { FT_Done_Face(face); face=nullptr; }
        };
        load(latin,"/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf");
        load(latin,"/usr/share/fonts/truetype/liberation2/LiberationSans-Bold.ttf");
        load(cjk,std::getenv("TEE3D_FONT"));
        load(cjk,"/usr/share/fonts/truetype/wqy/wqy-zenhei.ttc");
        load(cjk,"/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc");
        load(cjk,"/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc");
    }
    ~FontFaces()
    {
        if(latin) FT_Done_Face(latin);
        if(cjk) FT_Done_Face(cjk);
        if(library) FT_Done_FreeType(library);
    }

    float Render(wchar_t ch,uint8_t *cell,int stride)
    {
        FT_Face face=ch>127 && cjk ? cjk : latin;
        if(!face) face=cjk;
        if(!face || FT_Load_Char(face,ch,FT_LOAD_RENDER)) return 0;
        const auto &g=*face->glyph;
        for(int y=0;y<int(g.bitmap.rows);++y) {
            const int row=y+Pad+60-g.bitmap_top;
            if(row<0 || row>=Cell) continue;
            for(int x=0;x<int(g.bitmap.width);++x) {
                const int col=x+Pad+g.bitmap_left;
                if(col>=0 && col<Cell)
                    cell[4*(row*stride+col)]=g.bitmap.buffer[y*g.bitmap.pitch+x];
            }
        }
        return float(g.advance.x)/64.f;
    }
};

FontFaces &Faces()
{
    static FontFaces faces;
    return faces;
}
}

HRESULT Renderer::CreateFontAtlas()
{
    if(!Faces().latin && !Faces().cjk) {
        error="Install DejaVu Sans or set TEE3D_FONT to a TrueType font";
        return E_FAIL;
    }
    glyphHeight=76;
    glyphWidth=float(Cell)/glyphHeight;
    glyphPad=float(Pad)/glyphHeight;
    cachedLetters.clear();
    glyphs.resize(Cols*Rows);
    std::vector<uint8_t> pixels(AtlasW*AtlasH*4);
    for(int j=0;j<letters.count;++j) {
        const int x=(j%Cols)*Cell,y=(j/Cols)*Cell;
        const auto advance=Faces().Render(letters.chars[j],pixels.data()+4*(y*AtlasW+x),AtlasW);
        glyphs[j]={advance/glyphHeight,float(x)/AtlasW,float(y)/AtlasH};
    }
    const auto field=DistanceField(pixels.data());
    return UploadTexture(AtlasW,AtlasH,true,field.data(),font);
}

int Renderer::ChatGlyph(wchar_t ch)
{
    const auto found=cachedLetters.find(ch);
    if(found!=cachedLetters.npos) return letters.count+int(found);
    const int i=letters.count+int(cachedLetters.size());
    if(i>=int(glyphs.size())) return '?'-32;
    std::vector<uint8_t> pixels(Cell*Cell*4);
    if(!Faces().Render(ch,pixels.data(),Cell)) return '?'-32;
    const auto sdf=DistanceField(pixels.data(),Cell,Cell);
    const int x=(i%Cols)*Cell,y=(i/Cols)*Cell;
    glBindTexture(GL_TEXTURE_2D,font.srv);
    glTexSubImage2D(GL_TEXTURE_2D,0,x,y,Cell,Cell,GL_RED,GL_UNSIGNED_BYTE,sdf.data());
    glyphs[i]={glyphs[96].advance,float(x)/AtlasW,float(y)/AtlasH};
    cachedLetters+=ch;
    return i;
}
