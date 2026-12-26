#include "Input.h"
#include "Window.h"
#include <SDL.h>

void tee::RequestClose(NativeWindow)
{
    SDL_Event event{};
    event.type=SDL_QUIT;
    SDL_PushEvent(&event);
}

namespace {
int Key(SDL_Keycode key)
{
    if(key>=SDLK_a && key<=SDLK_z) return 'A'+key-SDLK_a;
    if(key>=SDLK_0 && key<=SDLK_9) return key;
    if(key>=SDLK_F1 && key<=SDLK_F7) return VK_F1+key-SDLK_F1;
    switch(key) {
    case SDLK_RETURN: case SDLK_KP_ENTER: return VK_RETURN;
    case SDLK_SPACE: return VK_SPACE;
    case SDLK_ESCAPE: return VK_ESCAPE;
    case SDLK_BACKSPACE: return VK_BACK;
    case SDLK_TAB: return VK_TAB;
    case SDLK_LCTRL: case SDLK_RCTRL: return VK_CONTROL;
    case SDLK_LSHIFT: return VK_LSHIFT;
    case SDLK_RSHIFT: return VK_RSHIFT;
    case SDLK_LEFT: return VK_LEFT;
    case SDLK_RIGHT: return VK_RIGHT;
    case SDLK_UP: return VK_UP;
    case SDLK_DOWN: return VK_DOWN;
    case SDLK_HOME: return VK_HOME;
    case SDLK_END: return VK_END;
    case SDLK_PAGEUP: return VK_PRIOR;
    case SDLK_PAGEDOWN: return VK_NEXT;
    case SDLK_DELETE: return VK_DELETE;
    case SDLK_PLUS: case SDLK_EQUALS: return VK_OEM_PLUS;
    case SDLK_MINUS: return VK_OEM_MINUS;
    case SDLK_KP_PLUS: return VK_ADD;
    case SDLK_KP_MINUS: return VK_SUBTRACT;
    default: return 0;
    }
}

void Change(bool down,bool &held,bool &pressed,bool &released)
{
    if(down==held) return;
    held=down;
    (down ? pressed : released)=true;
}
}

Input::~Input() { Shutdown(); }

bool Input::Initialize(SDL_Window *target)
{
    Shutdown();
    if(!target || !(id=SDL_GetWindowID(target))) return false;
    window=target;
    focused=SDL_GetKeyboardFocus()==window;
    SDL_StartTextInput();
    return true;
}

void Input::Shutdown()
{
    if(!window) return;
    if(captured) SDL_SetRelativeMouseMode(SDL_FALSE);
    SDL_StopTextInput();
    captured=focused=false;
    window=nullptr;
    pending={};
}

void Input::SetGameplayCapture(bool enabled)
{
    if(!window) return;
    pending={};
    if(enabled && focused) {
        SDL_StopTextInput();
        captured=SDL_SetRelativeMouseMode(SDL_TRUE)==0;
    } else {
        if(captured) SDL_SetRelativeMouseMode(SDL_FALSE);
        captured=false;
        if(focused) SDL_StartTextInput();
    }
}

bool Input::ReadyForFrame() const
{
    return window && focused;
}

void Input::HandleEvent(const SDL_Event &e)
{
    if(!window) return;
    if(e.type==SDL_WINDOWEVENT && e.window.windowID==id) {
        if(e.window.event==SDL_WINDOWEVENT_FOCUS_LOST || e.window.event==SDL_WINDOWEVENT_MINIMIZED) {
            focused=false;
            SetGameplayCapture(false);
            SDL_StopTextInput();
        } else if(e.window.event==SDL_WINDOWEVENT_FOCUS_GAINED) {
            focused=true;
            SDL_StartTextInput();
        }
        return;
    }
    if(!focused) return;
    auto &f=pending;
    if((e.type==SDL_KEYDOWN || e.type==SDL_KEYUP) && e.key.windowID==id) {
        const int key=Key(e.key.keysym.sym);
        if(!key) return;
        if(e.key.repeat) {
            if(!captured && f.keysDown[key] &&
               (key==VK_BACK || key==VK_DELETE || key==VK_LEFT || key==VK_RIGHT))
                f.keysPressed[key]=true;
            return;
        }
        Change(e.type==SDL_KEYDOWN,f.keysDown[key],f.keysPressed[key],f.keysReleased[key]);
        if(key==VK_LSHIFT || key==VK_RSHIFT)
            Change(f.keysDown[VK_LSHIFT] || f.keysDown[VK_RSHIFT],
                   f.keysDown[VK_SHIFT],f.keysPressed[VK_SHIFT],f.keysReleased[VK_SHIFT]);
    } else if(e.type==SDL_TEXTINPUT && e.text.windowID==id && !captured) {
        if(f.text.size()+SDL_strlen(e.text.text)<=512) f.text+=e.text.text;
    } else if(e.type==SDL_MOUSEMOTION && e.motion.windowID==id) {
        if(captured) { f.mouseDx+=e.motion.xrel; f.mouseDy+=e.motion.yrel; }
    } else if(e.type==SDL_MOUSEWHEEL && e.wheel.windowID==id) {
        f.wheel+=e.wheel.y*(e.wheel.direction==SDL_MOUSEWHEEL_FLIPPED ? -WHEEL_DELTA : WHEEL_DELTA);
    } else if((e.type==SDL_MOUSEBUTTONDOWN || e.type==SDL_MOUSEBUTTONUP) && e.button.windowID==id) {
        constexpr int buttons[]={-1,0,2,1,3,4};
        if(!e.button.button || e.button.button>=std::size(buttons)) return;
        const int index=buttons[e.button.button];
        Change(e.type==SDL_MOUSEBUTTONDOWN,f.mouseDown[index],f.mousePressed[index],f.mouseReleased[index]);
        if(!captured && index==0 && e.type==SDL_MOUSEBUTTONDOWN) {
            f.cursorX=e.button.x;
            f.cursorY=e.button.y;
        }
    }
}

InputFrame Input::ConsumeFrame()
{
    if(!ReadyForFrame()) return {};
    InputFrame frame=std::move(pending);
    pending={};
    pending.keysDown=frame.keysDown;
    pending.mouseDown=frame.mouseDown;
    if(!captured && !frame.mousePressed[0]) SDL_GetMouseState(&frame.cursorX,&frame.cursorY);
    return frame;
}
