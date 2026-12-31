#include "Game.h"
#include "Localization.h"

#include <cstdio>
#include <cstdlib>

// The pause test links the real input/update path but never creates a D3D
// device, renders a frame, shows a window, or takes desktop mouse capture.
void tee::App::DrawScene(bool) {}

namespace {

#define CHECK(condition) do { if(!(condition)) { \
    std::fprintf(stderr,"line %d: %s\n",__LINE__,#condition); std::exit(1); \
} } while(false)

void FrozenScene()
{
    tee::App app;
    app.InitWorld();
    app.GrantAll();
    app.Select(tee::Grenade);
    app.Fire();
    app.inputFrame.mouseDown[1]=true;
    app.UpdateInput(.008f);
    CHECK(app.shots.size()==1 && app.hook.Visible());
    const auto shot=app.shots.front();
    const auto hook=app.hook;
    const float time=app.time, cooldown=app.fireCooldown, yaw=app.yaw;
    const auto eye=app.camEye;
    app.inputFrame.keysPressed[VK_ESCAPE]=true;
    app.UpdateInput(.04f);
    CHECK(app.paused && app.time==time);
    app.inputFrame.mouseDx=550;
    app.inputFrame.mouseDown[0]=true;
    app.inputFrame.keysDown['W']=true;
    app.inputFrame.keysPressed[VK_F5]=true;
    app.inputFrame.keysPressed['1']=true;
    for(int i=0;i<240;++i) app.UpdateInput(1.f/60);
    CHECK(app.paused && app.time==time && app.fireCooldown==cooldown);
    CHECK(app.yaw==yaw && tee::LenSq(app.camEye-eye)==0 && !app.firstPerson);
    CHECK(app.weapon==tee::Grenade && app.shots.size()==1 && app.shots.front().life==shot.life);
    CHECK(app.hook.stage==hook.stage && tee::LenSq(app.hook.point-hook.point)==0);
    app.inputFrame.keysPressed[VK_ESCAPE]=true;
    app.UpdateInput(.1f);
    CHECK(!app.paused && app.time==time && app.inputFrame.mouseDx==0);
    app.UpdateInput(.01f);
    CHECK(app.time>time && app.yaw==yaw && !app.inputFrame.mouseDown[0]);
}

#ifdef _WIN32
void PointerMenu()
{
    tee::App app;
    app.InitWorld();
    app.hwnd=CreateWindowExW(0,L"STATIC",L"Pause check",WS_POPUP|WS_DISABLED,0,0,640,480,
                             nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    CHECK(app.hwnd && app.input.Initialize(app.hwnd) && !app.input.IsActive());
    app.SetPaused(true);
    LRESULT result{};
    auto message=[&](UINT id, WPARAM wp, LPARAM lp=0) {
        app.input.HandleMessage(app.hwnd,id,wp,lp,result);
    };
    CHECK(Input::SuspendsPlay(WM_ACTIVATE,WA_INACTIVE));
    CHECK(Input::SuspendsPlay(WM_ACTIVATEAPP,FALSE));
    CHECK(Input::SuspendsPlay(WM_CANCELMODE,0));
    CHECK(Input::SuspendsPlay(WM_SHOWWINDOW,FALSE));
    CHECK(Input::SuspendsPlay(WM_SIZE,SIZE_MINIMIZED));
    CHECK(Input::SuspendsPlay(WM_ENTERSIZEMOVE,0));
    CHECK(!Input::SuspendsPlay(WM_SIZE,SIZE_RESTORED));
    // Bringing the window back while paused must not restore mouse capture.
    message(WM_ACTIVATE,WA_ACTIVE);
    CHECK(!app.input.IsActive());
    message(WM_KEYDOWN,'A');
    message(WM_LBUTTONDOWN,0);
    message(WM_KILLFOCUS,0);
    const auto lost=app.input.ConsumeFrame();
    CHECK(!lost.mousePressed[0] && !lost.keysDown['A'] && !lost.keysPressed['A']);
    app.inputFrame.mousePressed[0]=true;
    app.inputFrame.cursorX=app.inputFrame.cursorY=5;
    app.UpdateInput(.1f);
    CHECK(app.paused);
    app.r.width=1440;
    app.r.height=900;
    app.inputFrame.cursorX=1098;
    app.inputFrame.cursorY=141;
    app.UpdateInput(.1f);
    MSG close{};
    CHECK(PeekMessageW(&close,app.hwnd,WM_CLOSE,WM_CLOSE,PM_REMOVE));
    app.inputFrame.cursorX=887;
    app.UpdateInput(.1f);
    CHECK(!app.paused && !app.input.IsActive() && !app.inputFrame.mousePressed[0]);
    // A stale activation/resize cannot grant capture to a background game,
    // even if a gameplay transition just requested relative input.
    message(WM_ACTIVATE,WA_ACTIVE);
    message(WM_SETFOCUS,0);
    message(WM_SIZE,SIZE_RESTORED);
    CHECK(!app.input.ReadyForFrame() && !app.input.IsActive());
    message(WM_KEYDOWN,'W');
    message(WM_MOUSEWHEEL,MAKEWPARAM(0,WHEEL_DELTA));
    message(WM_LBUTTONDOWN,0);
    const auto blocked=app.input.ConsumeFrame();
    CHECK(!blocked.keysDown['W'] && !blocked.mousePressed[0] && blocked.wheel==0);
    message(WM_KILLFOCUS,0);
    app.inputFrame=app.input.ConsumeFrame();
    app.UpdateInput(.02f);
    CHECK(!app.paused && !app.input.IsActive() && !app.hook.Visible());
    message(WM_KEYDOWN,'A',LPARAM(1)<<30);
    CHECK(!app.input.ConsumeFrame().keysDown['A']);
    app.start.Open(app);
    app.inputFrame.cursorX=309;
    app.inputFrame.cursorY=687;
    app.inputFrame.mousePressed[0]=true;
    app.UpdateInput(.01f);
    CHECK(PeekMessageW(&close,app.hwnd,WM_CLOSE,WM_CLOSE,PM_REMOVE));
    app.input.Shutdown();
    DestroyWindow(app.hwnd);
}

#endif

void AddressInput()
{
    tee::App app;
    app.InitWorld();
    app.r.width=1920;
    app.r.height=1080;
    app.SetPaused(true);
    auto click=[&](int x,int y) {
        app.inputFrame={};
        app.inputFrame.mousePressed[0]=true;
        app.inputFrame.cursorX=x;
        app.inputFrame.cursorY=y;
        app.UpdateInput(.01f);
    };
    auto edit=[&](const char *text,int key=0,bool ctrl=false) {
        app.inputFrame={};
        app.inputFrame.text=text;
        if(key) app.inputFrame.keysPressed[key]=true;
        app.inputFrame.keysDown[VK_CONTROL]=ctrl;
        app.UpdateInput(.01f);
    };
    const auto &field=app.menu.address;
    click(850,270);
    CHECK(field.focused && field.selected);
    edit("127.0.0.1:1234");
    CHECK(field.draft=="127.0.0.1:1234" && !field.selected);
    edit("",VK_BACK);
    CHECK(field.draft=="127.0.0.1:123");
    edit("",'A',true);
    CHECK(field.selected);
    edit("127.0.0.1:65536",VK_RETURN);
    CHECK(app.paused && field.focused && !app.network.Connecting());
    CHECK(!app.network.Status().empty() && field.draft=="127.0.0.1:65536");
    edit("",VK_DELETE);
    CHECK(field.draft.empty());
    click(1380,270); // Empty input must not fall back to the saved address.
    CHECK(app.paused && field.focused && !app.network.Connecting());
    edit("",VK_ESCAPE);
    CHECK(app.paused && !field.focused && field.draft.empty());
    click(850,270);
    edit("192.0.2.1");
    click(685,71);
    CHECK(!field.focused && field.draft.empty() && app.menu.page==tee::Menu::Players);
    edit("",VK_ESCAPE);
    CHECK(!app.paused);
}

void MenuActions()
{
    tee::App app;
    app.InitWorld();
    CHECK(!app.network.Connected() && !app.network.Connecting());
    app.r.width=1920;
    app.r.height=1080;
    app.SetPaused(true);
    auto click=[&](int x,int y) {
        CHECK(app.paused);
        app.inputFrame={};
        app.inputFrame.mousePressed[0]=true;
        app.inputFrame.cursorX=x;
        app.inputFrame.cursorY=y;
        app.UpdateInput(.01f);
    };
    click(685,71);
    CHECK(app.menu.page==tee::Menu::Players);
    click(868,71);
    CHECK(app.menu.page==tee::Menu::Server);
    click(1420,71);
    CHECK(app.menu.page==tee::Menu::Settings);
#ifdef _WIN32
    app.GiveNinja();
    const float ninjaTimeBeforeModeSwitch=app.ninja.remaining;
    CHECK(!app.switchMode && app.weapon==tee::Ninja);
    click(550,136);
    CHECK(app.switchMode && app.weapon==tee::Ninja &&
          app.ninja.remaining==ninjaTimeBeforeModeSwitch);
    app.switchMode=false;
#endif
    click(721,191);
    CHECK(app.volume<1.f);
    click(993,191);
    CHECK(std::abs(app.volume-.5f)<.001f);
    app.inputFrame.mousePressed[0]=false;
    app.inputFrame.mouseDown[0]=true;
    app.inputFrame.cursorX=1300; // Drag past the right edge of the track.
    app.UpdateInput(.01f);
    CHECK(app.volume==1.f);
    click(1372,253);
    CHECK(app.sensitivity>.0032f);
    click(1372,314);
    CHECK(app.cameraDistance>6.75f);
    click(1372,375);
    CHECK(app.r.fovDegrees==57.f && app.r.proj.m[1][1]>0);
    click(1335,439);
    CHECK(app.r.fovDegrees==56.f && app.cameraDistance==6.75f && app.showFps);
    click(502,71);
    click(903,170);
    CHECK(app.paused && app.menu.page==tee::Menu::About);
    app.inputFrame={};
    app.inputFrame.keysPressed[VK_ESCAPE]=true;
    app.UpdateInput(.01f);
    CHECK(app.paused && app.menu.page==tee::Menu::Game);
    click(501,169);
    CHECK(!app.paused && app.spectator);
    CHECK(app.chat.LastSystem()=="你加入了旁观队伍");
    app.SetPaused(true);
    click(682,169);
    CHECK(!app.paused && !app.spectator);
    CHECK(app.chat.LastSystem()=="你重新加入了游戏");

    app.SetPaused(true);
    click(1050,71);
    CHECK(app.menu.page==tee::Menu::Vote);
    click(625,190); // Current map is disabled.
    click(1380,296);
    CHECK(app.paused && !app.vote.active);
    click(625,238);
    click(1380,296);
    CHECK(!app.paused && app.vote.active && app.vote.type==tee::Proposal::Map);
    CHECK(app.vote.target==int(tee::ArenaId::DM1));
    CHECK(app.chat.LastSystem()=="你发起投票 · 更换地图：DM1");
    app.CastVote(false);
    CHECK(app.chat.LastSystem()=="投票未通过 · 更换地图：DM1（0 赞成，1 反对）");
    CHECK(!app.vote.active && app.arena.id==tee::ArenaId::Baseplate);

    app.SetPaused(true);
    click(1050,71);
    click(965,112);
    click(625,190);
    click(1380,393);
    CHECK(!app.paused && app.vote.active && app.vote.type==tee::Proposal::Kick && app.vote.target==0);
    app.CastVote(true);
    CHECK(app.bots[0].kicked);

    app.SetPaused(true);
    click(1050,71);
    click(1325,112);
    click(625,190); // First visible row now represents bot 1, not bot 0.
    click(1380,345);
    CHECK(!app.paused && app.vote.active && app.vote.type==tee::Proposal::Spectate && app.vote.target==1);
    app.CastVote(true);
    CHECK(app.bots[1].spectator);
}

void CreditsWalk()
{
    tee::App app;
    app.InitWorld(tee::ArenaId::DM1);
    app.GrantAll();
    app.Select(tee::Grenade);
    app.Fire();
    const auto savedPlayer=app.player;
    const auto savedShot=app.shots.front();
    app.r.width=1920;
    app.r.height=1080;
    for(const auto &ex:tee::Credits::exhibits) {
        app.SetPaused(true);
        auto click=[&](int x,int y) {
            app.inputFrame={};
            app.inputFrame.cursorX=x;
            app.inputFrame.cursorY=y;
            app.inputFrame.mousePressed[0]=true;
            app.UpdateInput(.01f);
        };
        app.menu.page=tee::Menu::Game;
        click(903,170);
        click(1300,476);
        CHECK(app.credits && !app.paused && !app.credits->Nearby());
        auto &scene=app.credits->scene;
        scene.yaw=std::atan2(ex.position.x,-ex.position.z);
        app.inputFrame.keysDown['W']=true;
        app.inputFrame.mouseDown[0]=true;
        for(int i=0;i<180 && !app.credits->Nearby();++i) app.UpdateInput(.01f);
        CHECK(app.credits->Nearby()==&ex && scene.grounded && scene.shots.empty());
        app.inputFrame={};
        app.inputFrame.keysDown['S']=true;
        for(int i=0;i<120 && app.credits->Nearby();++i) app.UpdateInput(.01f);
        CHECK(!app.credits->Nearby());
        scene.player={0,1,18};
        app.inputFrame={};
        app.UpdateInput(.01f);
        CHECK(tee::LenSq(scene.player-scene.arena.spawn)<.001f);
        app.inputFrame.keysPressed[VK_ESCAPE]=true;
        app.UpdateInput(.01f);
        CHECK(!app.credits && app.paused && app.menu.page==tee::Menu::About);
        CHECK(app.arena.id==tee::ArenaId::DM1 && tee::LenSq(app.player-savedPlayer)==0);
        CHECK(app.shots.size()==1 && app.shots.front().life==savedShot.life);
    }
}

void RosterChanges()
{
    // Exercise the real menu layout with synthetic peers, no connection.
    tee::App app;
    app.InitWorld();
    app.r.width=1920;
    app.r.height=1080;
    app.SetPaused(true);
    for(int id=51;id<=55;++id) {
        tee::Bot peer;
        peer.peerId=id;
        app.bots.push_back(peer);
    }
    auto click=[&](int x,int y) {
        CHECK(app.paused);
        app.inputFrame={};
        app.inputFrame.mousePressed[0]=true;
        app.inputFrame.cursorX=x;
        app.inputFrame.cursorY=y;
        app.UpdateInput(.01f);
    };
    click(685,71); // Player list
    click(1080,600);
    CHECK(app.menu.rosterPage==1);
    click(1050,71); // Vote
    click(965,112); // Kick
    CHECK(app.menu.rosterPage==0);
    click(1080,592); // Next page
    CHECK(app.menu.rosterPage==1);
    click(625,190);
    CHECK(app.menu.selectedPeer==54);
    app.bots[7].peerId=99; // The selected person left, replaced at the same index.
    click(1380,296);
    CHECK(app.paused && !app.vote.active);
    click(816,592); // Previous page
    CHECK(app.menu.rosterPage==0 && app.menu.target==-1 && !app.menu.selectedPeer);
    click(625,190);
    click(1380,535);
    CHECK(!app.paused && app.vote.active && app.vote.type==tee::Proposal::Kick && app.vote.target==0);
    app.SetPaused(true);
    click(1050,71);
    app.vote.choice=1;
    click(1100,239); // The other vote button is disabled once the vote is cast.
    CHECK(app.vote.active && app.vote.choice==1);
    app.vote.choice=0;
    click(1100,239);
    CHECK(!app.vote.active && !app.bots[0].kicked);
}

void LaunchMenu()
{
    // Last fixture in this process: first-run profile without touching the
    // user's settings. Keep the browser test off all configured networks.
#ifdef _WIN32
    SetEnvironmentVariableW(L"LOCALAPPDATA",nullptr);
#else
    unsetenv("XDG_CONFIG_HOME");
    unsetenv("HOME");
#endif
    tee::App app;
    app.InitWorld();
    app.LoadSettings();
    app.r.width=1160;
    app.r.height=720;
    app.start.Open(app);
    auto key=[&](int code,std::string text={}) {
        app.inputFrame={};
        app.inputFrame.keysPressed[code]=true;
        app.inputFrame.text=std::move(text);
        app.UpdateInput(.01f);
    };
    auto click=[&](int x,int y) {
        app.inputFrame={};
        app.inputFrame.cursorX=x;
        app.inputFrame.cursorY=y;
        app.inputFrame.mousePressed[0]=true;
        app.UpdateInput(.01f);
    };
    CHECK(app.profile.open && app.paused);
    click(835,131);
    CHECK(app.profile.open && tee::i18n::IsEnglish());
    key(VK_RETURN,"Launch");
    CHECK(!app.profile.open && app.profile.name=="Launch" && app.start.AtHome() && app.paused);
    key(VK_ESCAPE);
    CHECK(app.start.AtHome() && app.paused);
    key(VK_F1);
    CHECK(app.console.open);
    key(VK_ESCAPE);
    CHECK(!app.console.open && app.start.AtHome());

    click(149,480);
    CHECK(app.menu.page==tee::Menu::Settings && !app.start.AtHome());
    click(875,103);
    CHECK(!tee::i18n::IsEnglish() && app.menu.page==tee::Menu::Settings);
    click(675,337);
    CHECK(app.profile.open);
    key(VK_ESCAPE);
    CHECK(!app.profile.open && app.menu.page==tee::Menu::Settings);
    key(VK_ESCAPE);
    click(336,480);
    CHECK(app.menu.page==tee::Menu::About && app.paused);
    click(811,358);
    CHECK(app.credits && !app.paused);
    key(VK_ESCAPE);
    CHECK(!app.credits && app.menu.page==tee::Menu::About && app.paused);
    key(VK_ESCAPE);
    CHECK(app.start.AtHome());

    // While a refresh is pending, opening the list must not spawn a second
    // request. Delay Poll() until after dispatch so the fixture never races.
    app.browser.Refresh("");
    app.inputFrame={};
    app.inputFrame.cursorX=243;
    app.inputFrame.cursorY=332;
    app.inputFrame.mousePressed[0]=true;
    app.start.Panel(app,false);
    CHECK(app.menu.page==tee::Menu::Browser && !app.start.AtHome());
    click(775,135);
    CHECK(app.menu.page==tee::Menu::Game && !app.start.AtHome());
    click(212,54);
    CHECK(app.start.AtHome());
    click(243,406);
    CHECK(app.menu.page==tee::Menu::Game && !app.start.AtHome());
    click(420,203);
    CHECK(app.menu.address.focused);
    key(VK_RETURN,"127.0.0.1:65536");
    CHECK(!app.network.Status().empty() && !app.network.Connecting() && app.menu.address.focused);
    key(VK_ESCAPE);
    CHECK(!app.menu.address.focused && !app.start.AtHome());
    key(VK_ESCAPE);
    CHECK(app.start.AtHome() && app.paused && app.time==0);
    click(243,258);
    CHECK(!app.start.Active() && !app.paused && !app.inputFrame.mousePressed[0]);
    app.UpdateInput(.01f);
    CHECK(app.time>0 && app.attackAge>1);
    key(VK_ESCAPE);
    CHECK(app.paused && !app.start.Active());
    click(600,128);
    CHECK(app.paused && app.start.AtHome());
    key(VK_RETURN);
    CHECK(!app.paused && !app.start.Active());
}

} // namespace

int main()
{
    FrozenScene();
#ifdef _WIN32
    PointerMenu(); // SDL focus and capture are covered by input_sdl.
#endif
    AddressInput();
    MenuActions();
    CreditsWalk();
    RosterChanges();
    LaunchMenu();
    std::puts("Pause checks passed");
}
