#pragma once
#include <chrono>
#include <cstdint>
#ifdef _WIN32
#include "Common.h"
#else
struct SDL_Window;
#endif

namespace tee {
#ifdef _WIN32
using NativeWindow=HWND;
inline void RequestClose(NativeWindow window) { PostMessageW(window,WM_CLOSE,0,0); }
#else
using NativeWindow=SDL_Window *;
void RequestClose(NativeWindow window);
#endif

inline uint64_t ClockMillis()
{
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
} // namespace tee
