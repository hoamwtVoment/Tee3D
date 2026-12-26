#pragma once
#include "InputFrame.h"

// Window-local relative input for a Win32 game window.
//
// Integration:
//   1. Construct Input and call Initialize(hwnd) after creating the window.
//   2. Forward every WndProc message to HandleMessage before the app handles it:
//        LRESULT inputResult = 0;
//        if(input.HandleMessage(hwnd, msg, wParam, lParam, inputResult))
//            return inputResult;
//      Unhandled messages should continue through the app's normal WndProc.
//   3. SetGameplayCapture(true) when entering play. Focus loss only
//      releases input, never opens a menu. Call ConsumeFrame once per frame.
//   4. On shutdown call Shutdown().
//
// Raw mouse input and cursor centering are limited to focused gameplay.
// Activation never grants capture; menus use the system cursor.
// The module reports input only; it never changes camera or gameplay state.
#ifdef _WIN32
class Input final
{
public:
	Input() = default;
	~Input();
	Input(const Input &) = delete;
	Input &operator=(const Input &) = delete;

	bool Initialize(HWND hwnd);
	void Shutdown();
	void SetGameplayCapture(bool enabled);
	static bool SuspendsPlay(UINT message, WPARAM wParam);
	bool ReadyForFrame();

	// Returns true when the message has been fully handled. WM_INPUT is passed to
	// DefWindowProc internally after reading its payload, as required by Win32.
	bool HandleMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT &result);

	// Return current held states and edge events, then clear edge/delta accumulators.
	InputFrame ConsumeFrame();

	bool IsActive() const { return m_Active && HasFocus(); }

private:
	void SetActive(bool active);
	bool HasFocus() const;
	bool RegisterRawMouse(bool enable);
	void CenterCursor(InputFrame *frame = nullptr);
	void ResetInputs();
	void SetKey(UINT key, bool down, bool repeated);
	void SetMouseButton(int index, bool down);

	HWND m_Hwnd{};
	bool m_Initialized{};
	bool m_Active{};
	bool m_WantsCapture{};
	bool m_RawRegistered{};
	bool m_AbsoluteMouse{};
	POINT m_Click{};
	std::array<bool, 256> m_KeysDown{};
	std::array<bool, 256> m_KeysPressed{};
	std::array<bool, 256> m_KeysReleased{};
	std::array<bool, 5> m_MouseDown{};
	std::array<bool, 5> m_MousePressed{};
	std::array<bool, 5> m_MouseReleased{};
	int m_MouseDx{};
	int m_MouseDy{};
	int m_Wheel{};
	std::string m_Text;
};
#else
struct SDL_Window;
union SDL_Event;
class Input final
{
public:
    Input()=default;
    ~Input();
    Input(const Input &)=delete;
    Input &operator=(const Input &)=delete;
    bool Initialize(SDL_Window *window);
    void Shutdown();
    void SetGameplayCapture(bool enabled);
    bool ReadyForFrame() const;
    bool IsActive() const { return captured && ReadyForFrame(); }
    void HandleEvent(const SDL_Event &event);
    InputFrame ConsumeFrame();

private:
    SDL_Window *window{};
    unsigned id{};
    bool captured{},focused{};
    InputFrame pending;
};
#endif
