#pragma once

#include <array>
#include <string>
#ifdef _WIN32
#include <windows.h>
#else
// The headless room uses the same compact input snapshot as the client.
enum { VK_BACK=8, VK_TAB=9, VK_RETURN=13, VK_SHIFT=16, VK_CONTROL=17,
       VK_ESCAPE=27, VK_SPACE=32, VK_PRIOR=33, VK_NEXT=34, VK_END=35, VK_HOME=36,
       VK_LEFT=37, VK_UP=38, VK_RIGHT=39, VK_DOWN=40, VK_DELETE=46,
       VK_ADD=107, VK_SUBTRACT=109, VK_F1=112, VK_F2, VK_F3, VK_F4, VK_F5, VK_F6, VK_F7,
       VK_LSHIFT=160, VK_RSHIFT=161, VK_OEM_PLUS=187, VK_OEM_MINUS=189, WHEEL_DELTA=120 };
#endif

// Snapshot consumed once per game frame. Mouse deltas and wheel are accumulated
// from all messages since the previous ConsumeFrame() call.
struct InputFrame
{
	std::string text;
	std::array<bool, 256> keysDown{};
	std::array<bool, 256> keysPressed{};
	std::array<bool, 256> keysReleased{};
	// Indexes 0..4 represent left, right, middle, X1, X2.
	std::array<bool, 5> mouseDown{};
	std::array<bool, 5> mousePressed{};
	std::array<bool, 5> mouseReleased{};
	int mouseDx{};
	int mouseDy{};
	int cursorX{-1}, cursorY{-1}; // Client coordinates in menu mode.
	int wheel{}; // Raw WHEEL_DELTA units: +120 per notch up.
};
