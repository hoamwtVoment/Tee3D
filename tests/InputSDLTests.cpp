#include "Input.h"
#include <SDL.h>
#include <cstdio>

#define CHECK(expr) do { if(!(expr)) { \
    std::fprintf(stderr,"InputSDLTests:%d: %s (%s)\n",__LINE__,#expr,SDL_GetError()); return 1; \
} } while(false)

int main()
{
    CHECK(SDL_Init(SDL_INIT_VIDEO)==0);
    auto *window=SDL_CreateWindow("input",0,0,320,200,SDL_WINDOW_HIDDEN);
    Input input;
    CHECK(input.Initialize(window));
    const auto id=SDL_GetWindowID(window);
    auto focus=[&](bool active) {
        SDL_Event e{};
        e.type=SDL_WINDOWEVENT;
        e.window.windowID=id;
        e.window.event=active ? SDL_WINDOWEVENT_FOCUS_GAINED : SDL_WINDOWEVENT_FOCUS_LOST;
        input.HandleEvent(e);
    };
    auto key=[&](SDL_Keycode code,bool down,bool repeat=false) {
        SDL_Event e{};
        e.type=down ? SDL_KEYDOWN : SDL_KEYUP;
        e.key.windowID=id;
        e.key.keysym.sym=code;
        e.key.repeat=repeat;
        input.HandleEvent(e);
    };
    focus(true);
    key(SDLK_F2,true);
    key(SDLK_F2,false);
    key(SDLK_BACKSPACE,true);
    SDL_Event e{};
    e.type=SDL_TEXTINPUT;
    e.text.windowID=id;
    SDL_strlcpy(e.text.text,"测试",sizeof(e.text.text));
    input.HandleEvent(e);
    e={};
    e.type=SDL_MOUSEBUTTONDOWN;
    e.button.windowID=id;
    e.button.button=SDL_BUTTON_LEFT;
    e.button.x=41;
    e.button.y=22;
    input.HandleEvent(e);
    auto f=input.ConsumeFrame();
    CHECK(f.text=="测试" && f.keysPressed[VK_F2] && f.keysReleased[VK_F2]);
    CHECK(f.mousePressed[0] && f.cursorX==41 && f.cursorY==22);
    key(SDLK_BACKSPACE,true,true);
    CHECK(input.ConsumeFrame().keysPressed[VK_BACK]);
    input.SetGameplayCapture(true);
    CHECK(input.IsActive());
    key(SDLK_w,true);
    e={};
    e.type=SDL_MOUSEMOTION;
    e.motion.windowID=id;
    e.motion.xrel=9;
    e.motion.yrel=-5;
    input.HandleEvent(e);
    input.HandleEvent(e);
    e={};
    e.type=SDL_MOUSEWHEEL;
    e.wheel.windowID=id;
    e.wheel.y=1;
    input.HandleEvent(e);
    f=input.ConsumeFrame();
    CHECK(f.keysPressed['W'] && !f.mouseDown[0] && !f.keysDown[VK_BACK]);
    CHECK(f.mouseDx==18 && f.mouseDy==-10 && f.wheel==WHEEL_DELTA);
    key(SDLK_w,true,true);
    f=input.ConsumeFrame();
    CHECK(f.keysDown['W'] && !f.keysPressed['W'] && !f.mouseDx && !f.wheel);
    focus(false);
    key(SDLK_a,true);
    focus(true);
    f=input.ConsumeFrame();
    CHECK(!input.IsActive() && !f.keysDown['W'] && !f.keysDown['A']);
    input.Shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
