#include "Input.h"

#include <windowsx.h>

Input::~Input()
{
	Shutdown();
}

bool Input::Initialize(HWND hwnd)
{
	if(!hwnd || !IsWindow(hwnd))
		return false;

	if(m_Initialized)
		Shutdown();

	m_Hwnd = hwnd;
	m_Initialized = true;
	m_WantsCapture = false;
	return true;
}

void Input::Shutdown()
{
	if(!m_Initialized)
		return;

	SetActive(false);
	m_Hwnd = nullptr;
	m_Initialized = false;
	ResetInputs();
}

void Input::SetGameplayCapture(bool enabled)
{
	m_WantsCapture = enabled;
	ResetInputs(); // No stale click, wheel notch or look delta across the menu.
	SetActive(enabled);
}

bool Input::HasFocus() const
{
	return m_Initialized && GetForegroundWindow() == m_Hwnd && GetFocus() == m_Hwnd &&
		GetActiveWindow() == m_Hwnd && IsWindowVisible(m_Hwnd) && !IsIconic(m_Hwnd);
}

bool Input::SuspendsPlay(UINT message, WPARAM wParam)
{
	return message == WM_KILLFOCUS || message == WM_CANCELMODE ||
		message == WM_ENTERSIZEMOVE || message == WM_ENTERMENULOOP ||
		(message == WM_ACTIVATE && LOWORD(wParam) == WA_INACTIVE) ||
		(message == WM_SIZE && wParam == SIZE_MINIMIZED) ||
		((message == WM_ACTIVATEAPP || message == WM_SHOWWINDOW || message == WM_ENABLE) && !wParam);
}

bool Input::ReadyForFrame()
{
	// Activation messages can lag a foreground switch. Fail closed even when
	// a notification was missed, or centering failed while the window was covered.
	if(HasFocus())
		return true;
	SetActive(false);
	ResetInputs();
	return false;
}

bool Input::RegisterRawMouse(bool enable)
{
	if(enable == m_RawRegistered)
		return true;

	RAWINPUTDEVICE device{};
	device.usUsagePage = 0x01; // Generic Desktop Controls.
	device.usUsage = 0x02;     // Mouse.
	if(enable)
	{
		device.dwFlags = 0; // Foreground window only; no legacy input is suppressed.
		device.hwndTarget = m_Hwnd;
	}
	else
	{
		device.dwFlags = RIDEV_REMOVE;
		device.hwndTarget = nullptr;
	}

	if(!RegisterRawInputDevices(&device, 1, sizeof(device)))
		return false;

	m_RawRegistered = enable;
	return true;
}

void Input::SetActive(bool active)
{
	active = active && m_WantsCapture && HasFocus();
	if(!m_Initialized || active == m_Active)
		return;

	ResetInputs();
	m_Active = active;
	if(m_Active)
	{
		RegisterRawMouse(true);
		SetCursor(nullptr); // WM_SETCURSOR keeps it hidden only in our client area.
		CenterCursor();
	}
	else
	{
		RegisterRawMouse(false);
		// WM_SETCURSOR previously selected a null cursor. Make the system
		// pointer visible immediately without waiting for another mouse move.
		SetCursor(LoadCursorW(nullptr, IDC_ARROW));
	}
}

void Input::CenterCursor(InputFrame *frame)
{
	if(!m_Active)
		return;

	// Never use a desktop-wide clip. If the pointer leaves our client area
	// or a popup covers it, stop immediately rather than warping it back.
	RECT rect{};
	POINT cursor{};
	if(!HasFocus() || !GetCursorPos(&cursor) || WindowFromPoint(cursor) != m_Hwnd ||
		!ScreenToClient(m_Hwnd, &cursor) || !GetClientRect(m_Hwnd, &rect) || !PtInRect(&rect, cursor))
	{
		SetActive(false);
		return;
	}
	POINT center{(rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2};
	if(cursor.x == center.x && cursor.y == center.y)
		return;
	// Absolute-only devices and a failed Raw Input registration can still
	// use relative motion. Never add a second copy of the raw mouse delta.
	if(frame && (!m_RawRegistered || m_AbsoluteMouse) && !frame->mouseDx && !frame->mouseDy)
	{
		frame->mouseDx = cursor.x - center.x;
		frame->mouseDy = cursor.y - center.y;
	}
	if(!ClientToScreen(m_Hwnd, &center) || WindowFromPoint(center) != m_Hwnd ||
		!HasFocus() || !SetCursorPos(center.x, center.y))
		SetActive(false);
}

void Input::ResetInputs()
{
	m_KeysDown.fill(false);
	m_KeysPressed.fill(false);
	m_KeysReleased.fill(false);
	m_MouseDown.fill(false);
	m_MousePressed.fill(false);
	m_MouseReleased.fill(false);
	m_MouseDx = m_MouseDy = m_Wheel = 0;
	m_Text.clear();
	m_AbsoluteMouse = false;
}

void Input::SetKey(UINT key, bool down, bool repeated)
{
	if(key >= m_KeysDown.size())
		return;

	const bool wasDown = m_KeysDown[key];
	if(down)
	{
		if(repeated) {
			if(!m_WantsCapture && wasDown &&
			   (key==VK_BACK || key==VK_DELETE || key==VK_LEFT || key==VK_RIGHT))
				m_KeysPressed[key]=true;
			return;
		}
		m_KeysDown[key] = true;
		if(!wasDown)
			m_KeysPressed[key] = true;
	}
	else
	{
		m_KeysDown[key] = false;
		if(wasDown)
			m_KeysReleased[key] = true;
	}
}

void Input::SetMouseButton(int index, bool down)
{
	if(index < 0 || index >= static_cast<int>(m_MouseDown.size()))
		return;

	const bool wasDown = m_MouseDown[index];
	m_MouseDown[index] = down;
	if(down && !wasDown)
		m_MousePressed[index] = true;
	else if(!down && wasDown)
		m_MouseReleased[index] = true;
}

bool Input::HandleMessage(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT &result)
{
	if(!m_Initialized || hwnd != m_Hwnd)
		return false;

	if(SuspendsPlay(message,wParam))
	{
		SetActive(false);
		ResetInputs();
		return false;
	}

	// Detached is not paused. The first click back in the client is only
	// for recapturing relative look, not firing or attaching a hook.
	if(m_WantsCapture && !m_Active)
	{
		if(message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN)
		{
			SetActive(true);
			result = 0;
			return true;
		}
		if(message == WM_KEYDOWN || message == WM_KEYUP)
		{
			if(wParam != VK_ESCAPE && wParam != VK_F1 && wParam != VK_F2 && wParam != 'T')
				return false;
		}
		if(message >= WM_MOUSEFIRST && message <= WM_MOUSELAST)
			return false;
	}

	switch(message)
	{
	case WM_MOUSEMOVE:
		// Keep up with high-DPI flicks even when rendering at a low frame rate.
		// The fallback absolute path needs the original offset until ConsumeFrame.
		if(m_Active && m_RawRegistered && !m_AbsoluteMouse)
		{
			RECT rect{};
			POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
			if(GetClientRect(m_Hwnd, &rect))
			{
				InflateRect(&rect, -rect.right/4, -rect.bottom/4);
				if(!PtInRect(&rect, point))
					CenterCursor();
			}
		}
		return false;

	case WM_INPUT:
		if(IsActive() && m_RawRegistered)
		{
			RAWINPUT raw{};
			UINT size = sizeof(raw);
			const UINT bytes = GetRawInputData(reinterpret_cast<HRAWINPUT>(lParam), RID_INPUT,
				&raw, &size, sizeof(RAWINPUTHEADER));
			if(bytes != UINT(-1) && raw.header.dwType == RIM_TYPEMOUSE)
			{
				m_AbsoluteMouse = (raw.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) != 0;
				if(!m_AbsoluteMouse)
				{
					m_MouseDx += raw.data.mouse.lLastX;
					m_MouseDy += raw.data.mouse.lLastY;
				}
			}
		}
		// Required cleanup for foreground RIM_INPUT messages.
		result = DefWindowProcW(hwnd, message, wParam, lParam);
		return true;

	case WM_CHAR:
		if(!m_WantsCapture && wParam>=32 && wParam<=0xffff && m_Text.size()<512) {
			const wchar_t ch=wchar_t(wParam);
			char utf8[4]{};
			const int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,&ch,1,utf8,4,nullptr,nullptr);
			if(n>0) m_Text.append(utf8,n);
		}
		return true;
	case WM_KEYDOWN:
		SetKey(static_cast<UINT>(wParam), true, (lParam & (1LL << 30)) != 0);
		return true;

	case WM_KEYUP:
		SetKey(static_cast<UINT>(wParam), false, false);
		return true;

	case WM_SYSKEYDOWN:
		SetKey(static_cast<UINT>(wParam), true, (lParam & (1LL << 30)) != 0);
		return false; // Preserve system shortcuts such as Alt+F4.

	case WM_SYSKEYUP:
		SetKey(static_cast<UINT>(wParam), false, false);
		return false;

	case WM_LBUTTONDOWN:
		m_Click = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
		SetMouseButton(0, true);
		return true;
	case WM_LBUTTONUP: SetMouseButton(0, false); return true;
	case WM_RBUTTONDOWN: SetMouseButton(1, true); return true;
	case WM_RBUTTONUP: SetMouseButton(1, false); return true;
	case WM_MBUTTONDOWN: SetMouseButton(2, true); return true;
	case WM_MBUTTONUP: SetMouseButton(2, false); return true;
	case WM_XBUTTONDOWN: SetMouseButton(GET_XBUTTON_WPARAM(wParam) == XBUTTON1 ? 3 : 4, true); return true;
	case WM_XBUTTONUP: SetMouseButton(GET_XBUTTON_WPARAM(wParam) == XBUTTON1 ? 3 : 4, false); return true;
	case WM_MOUSEWHEEL:
		if(HasFocus())
		{
			m_Wheel += GET_WHEEL_DELTA_WPARAM(wParam);
			return true;
		}
		return false;
	default:
		return false;
	}
}

InputFrame Input::ConsumeFrame()
{
	InputFrame frame{};
	if(!ReadyForFrame())
		return frame;
	frame.text.swap(m_Text);
	frame.keysDown = m_KeysDown;
	frame.keysPressed = m_KeysPressed;
	frame.keysReleased = m_KeysReleased;
	frame.mouseDown = m_MouseDown;
	frame.mousePressed = m_MousePressed;
	frame.mouseReleased = m_MouseReleased;
	frame.mouseDx = m_MouseDx;
	frame.mouseDy = m_MouseDy;
	frame.wheel = m_Wheel;
	if(m_Active)
	{
		CenterCursor(&frame);
		if(!m_Active)
			return {};
	}
	else
	{
		// Hit-test the point of the click, not a later hover position.
		POINT point = m_Click;
		if(frame.mousePressed[0] || (GetCursorPos(&point) && ScreenToClient(m_Hwnd, &point)))
		{
			frame.cursorX = point.x;
			frame.cursorY = point.y;
		}
	}

	m_KeysPressed.fill(false);
	m_KeysReleased.fill(false);
	m_MousePressed.fill(false);
	m_MouseReleased.fill(false);
	m_MouseDx = 0;
	m_MouseDy = 0;
	m_Wheel = 0;
	return frame;
}
