#include "Game.h"
#include "Version.h"
#include "../../../client/WindowsSession.h"

namespace ninslash {
App *gApp{};
}

int session::RunNinslash(HINSTANCE instance,int show)
{
    using namespace ninslash;
    return Run<App,gApp>(instance,show,WindowTitle,[](const App &app) {
            return app.english ? L"Leave this game and switch to classic Tee3D?" : L"\u7ed3\u675f\u5f53\u524d\u5bf9\u5c40\uff0c\u5173\u95ed Ninslash\uff1f"; },
        [](App &app) {
            app.InitWorld(ArenaId::DM1);
            if(!smokeTest) app.LoadSettings();
            app.EnterHome(false);
            app.RollMap();
            return true;
        }, [](App &) { RememberMode(true); });
}
