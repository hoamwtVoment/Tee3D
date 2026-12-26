#include "Renderer.h"
#include "GLShaders.h"
#include <GL/glew.h>
#include <SDL.h>
#include <png.h>

namespace tee {
struct GlBuffer {
    GLuint name{};
    SDL_GLContext owner{SDL_GL_GetCurrentContext()};
    ~GlBuffer()
    {
        if(owner && owner==SDL_GL_GetCurrentContext()) glDeleteBuffers(1,&name);
    }
};

namespace {
void BindVertices(GLuint buffer)
{
    glBindBuffer(GL_ARRAY_BUFFER,buffer);
    constexpr int components[]={3,3,4,2};
    constexpr size_t offsets[]={offsetof(Vertex,position),offsetof(Vertex,normal),
                                offsetof(Vertex,color),offsetof(Vertex,u)};
    for(unsigned i=0;i<4;++i) {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i,components[i],GL_FLOAT,GL_FALSE,sizeof(Vertex),
                              reinterpret_cast<void *>(offsets[i]));
    }
}

GLuint Link(const char *vertex,const char *pixel,std::string &error)
{
    const GLuint program=glCreateProgram();
    char log[2048]{};
    GLint ok=0;
    for(auto stage:{GL_VERTEX_SHADER,GL_FRAGMENT_SHADER}) {
        const GLuint shader=glCreateShader(stage);
        const auto source=stage==GL_VERTEX_SHADER ? vertex : pixel;
        glShaderSource(shader,1,&source,nullptr);
        glCompileShader(shader);
        glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
        if(ok) glAttachShader(program,shader);
        else glGetShaderInfoLog(shader,sizeof(log),nullptr,log);
        glDeleteShader(shader);
        if(!ok) break;
    }
    if(ok) {
        glLinkProgram(program);
        glGetProgramiv(program,GL_LINK_STATUS,&ok);
        if(!ok) glGetProgramInfoLog(program,sizeof(log),nullptr,log);
    }
    if(ok) return program;
    glDeleteProgram(program);
    error=log;
    return 0;
}
}

Renderer::~Renderer() { Shutdown(); }

HRESULT Renderer::Init(NativeWindow hwnd,int w,int h,bool)
{
    window=hwnd;
    context=SDL_GL_CreateContext(window);
    if(!context) { error=SDL_GetError(); return E_FAIL; }
    glewExperimental=GL_TRUE;
    if(glewInit()!=GLEW_OK || !GLEW_VERSION_4_2) {
        error="OpenGL 4.2 is required";
        SDL_GL_DeleteContext(context);
        context=nullptr;
        return E_FAIL;
    }
    glGetError(); // Some core drivers report GL_INVALID_ENUM during GLEW discovery.
    glGenVertexArrays(1,&vao);
    glBindVertexArray(vao);
    glGenBuffers(1,&uiVB);
    glGenBuffers(1,&cb);
    glBindBuffer(GL_UNIFORM_BUFFER,cb);
    glBufferData(GL_UNIFORM_BUFFER,sizeof(Constants),nullptr,GL_STREAM_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER,0,cb);
    glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
    glDepthFunc(GL_LEQUAL);
    glCullFace(GL_FRONT);
    int msaa{};
    glGetIntegerv(GL_SAMPLES,&msaa);
    samples=std::max(1,msaa);
    if(FAILED(Resize(w,h)) || FAILED(CreatePrograms()) || FAILED(CreateGeometry()) ||
       FAILED(LoadAssets()) || FAILED(CreateFontAtlas()) || FAILED(CreateEmoteAtlas())) {
        if(error.empty()) error="OpenGL initialization failed";
        return E_FAIL;
    }
    ready=true;
    return S_OK;
}

HRESULT Renderer::CreatePrograms()
{
    using namespace glsl;
    const char *fragments[]={PSSolid,PSSky,PSPlate,PSSprite,PSDecal,PSFont,PSRound};
    static_assert(std::size(fragments)==size_t(Shader::Count));
    for(size_t i=0;i<programs.size();++i) {
        const auto type=Shader(i);
        const char *vertex=type==Shader::Sky ? VSSky :
            (type==Shader::Font || type==Shader::Round) ? VSUI : VS;
        programs[i]=Link(vertex,fragments[i],error);
        if(!programs[i]) return E_FAIL;
    }
    spriteUI=Link(VSUI,PSSprite,error);
    return spriteUI ? S_OK : E_FAIL;
}

HRESULT Renderer::Resize(int w,int h)
{
    if(w<=0 || h<=0) return E_FAIL;
    width=w;
    height=h;
    SetFov(fovDegrees);
    if(context) glViewport(0,0,w,h);
    return S_OK;
}

HRESULT Renderer::CreateMesh(Mesh &mesh,std::span<const Vertex> vertices)
{
    if(!context || vertices.empty()) return E_FAIL;
    auto storage=std::make_shared<GlBuffer>();
    glGenBuffers(1,&storage->name);
    glBindBuffer(GL_ARRAY_BUFFER,storage->name);
    glBufferData(GL_ARRAY_BUFFER,vertices.size_bytes(),vertices.data(),GL_STATIC_DRAW);
    if(glGetError()!=GL_NO_ERROR) return E_FAIL;
    mesh.vertices=std::move(storage);
    mesh.count=unsigned(vertices.size());
    return S_OK;
}

HRESULT Renderer::UploadTexture(unsigned w,unsigned h,bool single,const uint8_t *data,Texture &out)
{
    GLuint name{};
    glGenTextures(1,&name);
    textures.push_back(name);
    glBindTexture(GL_TEXTURE_2D,name);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,single ? GL_LINEAR : GL_LINEAR_MIPMAP_LINEAR);
    glTexParameterf(GL_TEXTURE_2D,GL_TEXTURE_MAX_LOD,4.f);
    glTexImage2D(GL_TEXTURE_2D,0,single ? GL_R8 : GL_RGBA8,w,h,0,
                 single ? GL_RED : GL_RGBA,GL_UNSIGNED_BYTE,data);
    if(!single) glGenerateMipmap(GL_TEXTURE_2D);
    if(glGetError()!=GL_NO_ERROR) return E_FAIL;
    out={name,int(w),int(h)};
    return S_OK;
}

HRESULT Renderer::LoadTexture(const std::filesystem::path &path,Texture &out)
{
    png_image image{};
    image.version=PNG_IMAGE_VERSION;
    if(!png_image_begin_read_from_file(&image,path.c_str())) {
        error=path.string()+": "+image.message;
        return E_FAIL;
    }
    if(image.width>8192 || image.height>8192) { png_image_free(&image); return E_FAIL; }
    image.format=PNG_FORMAT_RGBA;
    std::vector<uint8_t> data(PNG_IMAGE_SIZE(image));
    if(!png_image_finish_read(&image,nullptr,data.data(),0,nullptr)) {
        error=image.message;
        png_image_free(&image);
        return E_FAIL;
    }
    // Match the premultiplied WIC atlas before generating mip levels.
    for(size_t i=0;i<data.size();i+=4)
        for(size_t j=i;j<i+3;++j) data[j]=uint8_t((data[j]*data[i+3]+127)/255);
    return UploadTexture(image.width,image.height,false,data.data(),out);
}

HRESULT Renderer::LoadAssets()
{
    using namespace tee3d::assets;
    std::error_code ec;
    const auto root=std::filesystem::read_symlink("/proc/self/exe",ec).parent_path();
    if(ec) { error=ec.message(); return E_FAIL; }
    resourceRoot=root/"resources";
    if(FAILED(LoadTexture(AtlasPath(root,Atlas::Tee),teeSkin))) return E_FAIL;
    return LoadTexture(AtlasPath(root,Atlas::Game),gameAtlas);
}

void Renderer::Begin(float time)
{
    time_=time;
    glBindVertexArray(vao);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glClearColor(.8f,.9f,.98f,1);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
}

void Renderer::ClearDepth() { glClear(GL_DEPTH_BUFFER_BIT); }
void Renderer::Bind(const Mesh &mesh) { BindVertices(mesh.vertices->name); }
void Renderer::Use(Shader shader) { glUseProgram(programs[size_t(shader)]); }
void Renderer::SetTexture(TextureView texture) { glBindTexture(GL_TEXTURE_2D,texture); }

void Renderer::DrawBackdrop(bool plate)
{
    Bind(quad);
    glDisable(GL_DEPTH_TEST);
    Use(Shader::Sky);
    SetConstants(Basis(cameraRight*(2/proj.m[0][0]),cameraUp*(2/proj.m[1][1]),-cameraForward,cameraForward),{});
    glDrawArrays(GL_TRIANGLES,0,quad.count);
    glEnable(GL_DEPTH_TEST);
    if(!plate) return;
    Use(Shader::Plate);
    SetConstants(Basis({400,0,0},{0,0,-400},{0,1,0}),{});
    glDrawArrays(GL_TRIANGLES,0,quad.count);
}

void Renderer::Draw(const Mesh &mesh,const M4 &world,Color color,float ink,Paint paint)
{
    if(!mesh.vertices) return;
    Bind(mesh);
    Use(Shader::Solid);
    const auto alpha=samples>1 && paint!=Paint::Wave ? GL_SAMPLE_ALPHA_TO_COVERAGE : GL_BLEND;
    if(actorAlpha<1) {
        color.a*=actorAlpha;
        glEnable(alpha);
    }
    if(ink>0) {
        glEnable(GL_CULL_FACE);
        SetConstants(world,Color::Hex(0x12101a,actorAlpha),ink,float(Paint::Flat));
        glDrawArrays(GL_TRIANGLES,0,mesh.count);
        glDisable(GL_CULL_FACE);
    }
    SetConstants(world,color,0,float(paint));
    if(paint==Paint::Wave) { glDepthMask(GL_FALSE); glEnable(GL_BLEND); }
    glDrawArrays(GL_TRIANGLES,0,mesh.count);
    if(paint==Paint::Wave) glDepthMask(GL_TRUE);
    if(paint==Paint::Wave || actorAlpha<1) glDisable(alpha);
}

void Renderer::Sprite(const Texture &tex,V3 center,V3 across,V3 up,
                      const std::array<float,4> &uv,Color tint,bool translucent)
{
    if(!tex.srv) return;
    Bind(quad);
    Use(Shader::Sprite);
    SetTexture(tex.srv);
    SetConstants(Basis(across,up,Normalize(Cross(across,up)),center),tint,0,0,0,0,uv);
    const auto alpha=translucent || samples==1 ? GL_BLEND : GL_SAMPLE_ALPHA_TO_COVERAGE;
    glEnable(alpha);
    if(translucent) glDepthMask(GL_FALSE);
    glDrawArrays(GL_TRIANGLES,0,quad.count);
    glDisable(alpha);
    if(translucent) glDepthMask(GL_TRUE);
}

void Renderer::Mark(Decal kind,V3 center,V3 across,V3 up,Color color,float param)
{
    Bind(quad);
    Use(Shader::Decal);
    SetConstants(Basis(across,up,Normalize(Cross(across,up)),center),color,0,0,float(kind),param);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    glDrawArrays(GL_TRIANGLES,0,quad.count);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
}

void Renderer::FlushUI()
{
    if(uiVertices.empty()) return;
    BindVertices(uiVB);
    glBufferData(GL_ARRAY_BUFFER,uiVertices.size()*sizeof(Vertex),uiVertices.data(),GL_STREAM_DRAW);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    for(const auto &run:uiRuns) {
        if(run.shader==Shader::Sprite) glUseProgram(spriteUI);
        else Use(run.shader);
        SetTexture(run.texture);
        glDrawArrays(GL_TRIANGLES,run.offset,run.count);
    }
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    uiRuns.clear();
    uiVertices.clear();
    if(cachedLetters.size()>220) cachedLetters.clear();
}

HRESULT Renderer::SaveFrame(const std::filesystem::path &path)
{
    std::vector<uint8_t> rgba(size_t(width)*height*4);
    glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());
    if(glGetError()!=GL_NO_ERROR) return E_FAIL;
    png_image image{};
    image.version=PNG_IMAGE_VERSION;
    image.width=width;
    image.height=height;
    image.format=PNG_FORMAT_RGBA;
    return png_image_write_to_file(&image,path.c_str(),0,rgba.data(),-4*width,nullptr) ? S_OK : E_FAIL;
}

void Renderer::Present(bool vsync)
{
    if(SDL_GL_GetSwapInterval()!=int(vsync)) SDL_GL_SetSwapInterval(int(vsync));
    SDL_GL_SwapWindow(window);
}

void Renderer::Shutdown()
{
    ready=false;
    if(!context) return;
    quad={}; sphere={}; drum={}; stick={}; block={}; puff={}; spike={};
    ninjaHood={}; ninjaBlade={}; chainLink={}; hookTip={}; landscape={};
    font={}; teeSkin={}; gameAtlas={}; emoteAtlas={};
    glDeleteTextures(int(textures.size()),textures.data());
    textures.clear();
    for(auto &program:programs) if(program) glDeleteProgram(program);
    if(spriteUI) glDeleteProgram(spriteUI);
    glDeleteBuffers(1,&cb);
    glDeleteBuffers(1,&uiVB);
    glDeleteVertexArrays(1,&vao);
    SDL_GL_DeleteContext(context);
    context=nullptr;
}
} // namespace tee
