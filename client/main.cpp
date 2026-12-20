#include "Game.h"
#include "Localization.h"
#include "Preview.h"
#include "Resource.h"
#include "Version.h"

namespace tee {

App *gApp{};

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
	if(gApp)
	{
		LRESULT inputResult = 0;
		if(gApp->input.HandleMessage(hwnd, msg, wp, lp, inputResult))
			return inputResult;
		if(hwnd == gApp->hwnd && gApp->r.ready && Input::SuspendsPlay(msg, wp))
		{
			gApp->emotes.Cancel();
			if(gApp->network.Connected()) gApp->network.Controls(*gApp,true);
		}
	}

	switch(msg)
	{
	case WM_SIZE:
		if(gApp && gApp->r.ready && wp != SIZE_MINIMIZED &&
			FAILED(gApp->r.Resize(LOWORD(lp), HIWORD(lp))))
			PostMessageW(hwnd, WM_CLOSE, 0, 0);
		return 0;
	case WM_SETCURSOR:
		if(gApp && hwnd == gApp->hwnd && LOWORD(lp) == HTCLIENT && gApp->input.IsActive())
		{
			SetCursor(nullptr);
			return TRUE;
		}
		break;
	case WM_CLOSE:
		if(gApp) gApp->input.Shutdown();
		DestroyWindow(hwnd);
		return 0;
	case WM_DESTROY:
		PostQuitMessage(0);
		return 0;
	default:
		break;
	}
	return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace tee

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show)
{
	using namespace tee;

	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
	if(const auto preview = RunPreviewIfRequested(instance))
		return *preview;

	App app;
	gApp = &app;
	app.InitWorld(ArenaId::DM1);
	if(!app.arena.error.empty())
	{
		MessageBoxA(nullptr, app.arena.error.c_str(), "Tee 3D - resources/maps", MB_ICONERROR);
		gApp = nullptr;
		return 4;
	}
	app.LoadSettings();

	WNDCLASSEXW windowClass{};
	windowClass.cbSize = sizeof(windowClass);
	windowClass.style = CS_HREDRAW | CS_VREDRAW;
	windowClass.lpfnWndProc = WndProc;
	windowClass.hInstance = instance;
	auto loadIcon = [instance](int width, int height) {
		return static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(IDI_TEE3D),
			IMAGE_ICON, GetSystemMetrics(width), GetSystemMetrics(height), LR_SHARED));
	};
	windowClass.hIcon = loadIcon(SM_CXICON, SM_CYICON);
	windowClass.hIconSm = loadIcon(SM_CXSMICON, SM_CYSMICON);
	windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
	windowClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
	windowClass.lpszClassName = L"Tee3DWindow";
	if(!RegisterClassExW(&windowClass))
	{
		gApp = nullptr;
		return 1;
	}

	RECT work{};
	SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
	RECT rect{0, 0, std::min(1440L, std::max(640L, work.right-work.left-60)),
		std::min(900L, std::max(400L, work.bottom-work.top-86))};
	AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);
	app.hwnd = CreateWindowExW(0, windowClass.lpszClassName, WindowTitle,
		WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
		rect.right - rect.left, rect.bottom - rect.top,
		nullptr, nullptr, instance, nullptr);
	if(!app.hwnd)
	{
		gApp = nullptr;
		return 1;
	}

	RECT client{};
	GetClientRect(app.hwnd, &client);
	HRESULT hr = app.r.Init(app.hwnd, client.right, client.bottom);
	if(FAILED(hr))
	{
		MessageBoxA(app.hwnd, app.r.error.empty() ? "Direct3D 11 initialization failed." :
			app.r.error.c_str(), "Tee 3D", MB_ICONERROR);
		DestroyWindow(app.hwnd);
		gApp = nullptr;
		return 2;
	}

	// Neither initializing input nor gaining focus should grab the pointer.
	if(!app.input.Initialize(app.hwnd))
	{
		MessageBoxW(app.hwnd, L"Could not initialize mouse/keyboard input.", L"Tee 3D", MB_ICONERROR);
		app.r.Shutdown();
		DestroyWindow(app.hwnd);
		gApp = nullptr;
		return 3;
	}

	if(!i18n::Load(app.r.resourceRoot/"languages"/"en.txt"))
		app.console.Notice("Cannot load resources/languages/en.txt; using Chinese text.",true);
	if(!app.audio.Init(app.r.resourceRoot/"audio"))
		OutputDebugStringW(L"Audio output unavailable. Continuing without sound.\n");
	app.audio.SetMuted(app.muted);
	app.start.Open(app);
	ShowWindow(app.hwnd, show);
	UpdateWindow(app.hwnd);
	app.input.SetGameplayCapture(!app.paused);
	app.UpdateCamera();

	LARGE_INTEGER frequency{}, last{}, now{};
	QueryPerformanceFrequency(&frequency);
	QueryPerformanceCounter(&last);
	MSG msg{};
	bool running = true;
	while(running)
	{
		while(PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
		{
			if(msg.message == WM_QUIT)
			{
				running = false;
				break;
			}
			TranslateMessage(&msg);
			DispatchMessageW(&msg);
		}
		if(!running)
			break;
		if(IsIconic(app.hwnd))
		{
			WaitMessage();
			QueryPerformanceCounter(&last);
			continue;
		}

		QueryPerformanceCounter(&now);
		float dt = static_cast<float>(double(now.QuadPart - last.QuadPart) / frequency.QuadPart);
		last = now;
		app.Frame(dt);
	}

	app.SaveSettings();
	app.input.Shutdown();
	app.audio.Shutdown();
	app.r.Shutdown();
	gApp = nullptr;
	return 0;
}
