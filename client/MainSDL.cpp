#include "Game.h"
#include "Localization.h"
#include "Version.h"
#include <SDL.h>
#include <csignal>
#include <cstdio>

namespace tee {
App *gApp{};

static int Run(SDL_Window *window,const char *capture)
{
    App app;
    gApp=&app;
    app.hwnd=window;
    app.InitWorld(ArenaId::DM1);
    if(!app.arena.error.empty()) {
        std::fprintf(stderr,"%s\n",app.arena.error.c_str());
        return 4;
    }
    if(!capture) app.LoadSettings();
    int w,h;
    SDL_GetWindowSize(window,&w,&h);
    if(FAILED(app.r.Init(window,w,h))) {
        std::fprintf(stderr,"Renderer: %s\n",app.r.error.c_str());
        return 2;
    }
    if(!app.input.Initialize(window)) return 3;
    if(!i18n::Load(app.r.resourceRoot/"languages"/"en.txt"))
        app.console.Notice("Cannot load resources/languages/en.txt; using Chinese text.",true);
    if(!app.audio.Init(app.r.resourceRoot/"audio"))
        std::fprintf(stderr,"Audio unavailable: %s\n",SDL_GetError());
    app.audio.SetMuted(app.muted);
    app.start.Open(app);
    app.UpdateCamera();
    if(capture) {
        const std::filesystem::path folder=capture;
        app.DrawScene();
        if(FAILED(app.r.SaveFrame(folder/"menu.png"))) return 5;
        // A hidden window never gets real focus. Exercise the SDL translation
        // and capture transition instead of writing a synthetic game frame.
        SDL_Event event{};
        event.type=SDL_WINDOWEVENT;
        event.window.windowID=SDL_GetWindowID(window);
        event.window.event=SDL_WINDOWEVENT_FOCUS_GAINED;
        app.input.HandleEvent(event);
        event={};
        event.type=SDL_KEYDOWN;
        event.key.windowID=SDL_GetWindowID(window);
        event.key.keysym.sym=SDLK_RETURN;
        app.input.HandleEvent(event);
        app.inputFrame=app.input.ConsumeFrame();
        app.UpdateInput(.016f);
        if(app.start.Active() || app.paused || !app.input.IsActive()) return 6;
        app.UpdateCamera();
        app.DrawScene();
        if(FAILED(app.r.SaveFrame(folder/"arena.png"))) return 7;
        return 0;
    }
    using Clock=std::chrono::steady_clock;
    auto last=Clock::now();
    bool running=true;
    while(running) {
        SDL_Event event;
        while(SDL_PollEvent(&event)) {
            if(event.type==SDL_QUIT) running=false;
            app.input.HandleEvent(event);
            if(event.type!=SDL_WINDOWEVENT) continue;
            switch(event.window.event) {
            case SDL_WINDOWEVENT_CLOSE: running=false; break;
            case SDL_WINDOWEVENT_SIZE_CHANGED:
                app.r.Resize(event.window.data1,event.window.data2);
                break;
            case SDL_WINDOWEVENT_FOCUS_LOST:
            case SDL_WINDOWEVENT_MINIMIZED:
                app.emotes.Cancel();
                if(app.network.Connected()) app.network.Controls(app,true);
                break;
            case SDL_WINDOWEVENT_FOCUS_GAINED:
                app.input.SetGameplayCapture(!app.paused && !app.console.open && !app.chat.open);
                break;
            }
        }
        if(!running) break;
        if(SDL_GetWindowFlags(window)&SDL_WINDOW_MINIMIZED) {
            SDL_Delay(30);
            last=Clock::now();
            continue;
        }
        auto now=Clock::now();
        app.Frame(std::chrono::duration<float>(now-last).count());
        last=now;
    }
    app.SaveSettings();
    return 0;
}
} // namespace tee

int main(int argc,char **argv)
{
    std::signal(SIGPIPE,SIG_IGN);
    const char *capture=argc==3 && std::string_view(argv[1])=="--smoke-test" ? argv[2] : nullptr;
    if(SDL_Init(SDL_INIT_VIDEO)!=0) { std::fprintf(stderr,"%s\n",SDL_GetError()); return 1; }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);
    const std::string title=std::string("Tee 3D  ")+tee::Version;
    SDL_Window *window=nullptr;
    for(int samples:{4,0}) {
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS,samples ? 1 : 0);
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES,samples);
        window=SDL_CreateWindow(title.c_str(),SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,
            capture ? 960 : 1280,capture ? 540 : 720,
            SDL_WINDOW_OPENGL|SDL_WINDOW_RESIZABLE|(capture ? SDL_WINDOW_HIDDEN : SDL_WINDOW_SHOWN));
        if(window) break;
    }
    int result=1;
    if(window) {
        result=tee::Run(window,capture);
        tee::gApp=nullptr;
        SDL_DestroyWindow(window);
    } else std::fprintf(stderr,"SDL: %s\n",SDL_GetError());
    SDL_Quit();
    return result;
}
