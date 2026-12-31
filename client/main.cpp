#include "Game.h"
#include "Localization.h"
#include "Preview.h"
#include "Version.h"
#include "WindowsSession.h"
#include "UserDirectory.h"
#include <fstream>

void session::RememberMode(bool ninslash)
{
    if(smokeTest) return;
    const auto dir=tee::UserDir();
    if(dir.empty()) return;
    std::error_code error;
    std::filesystem::create_directories(dir,error);
    if(!error) std::ofstream(dir/"game-mode.txt")<<(ninslash ? "ninslash" : "classic");
}

namespace tee {
App *gApp{};

int RunClassic(HINSTANCE instance,int show)
{
    return session::Run<App,gApp>(instance,show,WindowTitle,
        [](const App &) { return i18n::IsEnglish() ? L"Leave the current game and enable Ninslash?" : L"\u7ed3\u675f\u5f53\u524d\u5bf9\u5c40\uff0c\u5f00\u542f Ninslash\uff1f"; },
        [](App &app) {
            app.InitWorld(ArenaId::DM1);
            if(!app.arena.error.empty()) {
                if(!session::smokeTest) MessageBoxA(nullptr,app.arena.error.c_str(),"Tee 3D - resources/maps",MB_ICONERROR);
                return false;
            }
            if(!session::smokeTest) app.LoadSettings();
            return true;
        }, [](App &app) {
            if(!i18n::Load(app.r.resourceRoot/"languages"/"en.txt"))
                app.console.Notice("Cannot load resources/languages/en.txt; using Chinese text.",true);
            app.start.Open(app);
            session::RememberMode(false);
        });
}
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR args,int show)
{
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if(const auto preview=tee::RunPreviewIfRequested(instance)) return *preview;
    if(std::wstring_view(args)==L"--smoke-modes") {
        session::smokeTest=true;
        for(auto run:{tee::RunClassic,session::RunNinslash,tee::RunClassic}) {
            if(run(instance,SW_HIDE)!=session::ChangeMode) return 5;
        }
        return 0;
    }
    const auto dir=tee::UserDir();
    std::string mode;
    if(!dir.empty() && std::wstring_view(args)!=L"--classic")
        std::ifstream(dir/"game-mode.txt")>>mode;
    bool mod=mode=="ninslash";
    const bool fallbackTest=std::wstring_view(args)==L"--smoke-fallback";
    if(fallbackTest) {
        session::smokeTest=true;
        if(!mod) return 5;
        show=SW_HIDE;
    }
    for(;;) {
        const int result=mod ? session::RunNinslash(instance,show) : tee::RunClassic(instance,show);
        if(mod && result!=session::ChangeMode && result!=0) {
            if(fallbackTest && result!=2) return 5;
            session::RememberMode(false);
            mod=false;
            continue;
        }
        if(fallbackTest) return !mod && result==session::ChangeMode ? 0 : 5;
        if(result!=session::ChangeMode) return result;
        mod=!mod;
    }
}
