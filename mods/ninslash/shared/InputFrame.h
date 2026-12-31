#pragma once

#include <array>
#include <string>
#ifdef _WIN32
#include <windows.h>
#else
// The headless room uses the same compact input snapshot as the client.
enum { VK_TAB=9, VK_CONTROL=17, VK_SPACE=32, VK_ADD=107, VK_SUBTRACT=109,
       VK_F5=116, VK_F6=117, VK_F7=118, VK_OEM_PLUS=187, VK_OEM_MINUS=189, WHEEL_DELTA=120 };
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
