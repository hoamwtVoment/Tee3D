#include "Game.h"

#include <cstdio>
#include <cstdlib>

// The pause test links the real input/update path but never creates a D3D
// device, renders a frame, shows a window, or takes desktop mouse capture.
void ninslash::App::DrawScene(bool) {}

namespace {

#define CHECK(condition) do { if(!(condition)) { \
    std::fprintf(stderr,"line %d: %s\n",__LINE__,#condition); std::exit(1); \
} } while(false)

void CharacterCycle()
{
    ninslash::App app;
    app.InitWorld();
    CHECK(app.outfit==ninslash::Outfit{});
    for(auto model : {ninslash::Outfit::Robo(),ninslash::Outfit::Tee(),ninslash::Outfit{}}) {
        app.inputFrame.keysPressed[VK_F8]=true;
        app.UpdateInput(.008f);
        CHECK(app.outfit==model);
    }
}

void HomeFlow()
{
    ninslash::App app;
    app.InitWorld(ninslash::ArenaId::DM1);
    app.r.width=1280;
    app.r.height=720;
    auto key=[&](int k) {
        app.inputFrame={};
        app.inputFrame.keysPressed[k]=true;
        app.UpdateInput(.01f);
    };
    auto click=[&](int x,int y) {
        app.inputFrame={};
        app.inputFrame.cursorX=x;
        app.inputFrame.cursorY=y;
        app.inputFrame.mousePressed[0]=true;
        app.UpdateInput(.01f);
    };
    app.EnterHome(false);
    CHECK(app.home && app.paused && !app.profile.open);
    key(VK_RETURN);
    CHECK(app.profile.open && app.menu.page==ninslash::Menu::Start);
    key(VK_ESCAPE);
    CHECK(!app.profile.open && app.menu.page==ninslash::Menu::Home);
    app.profile.name="Pilot";
    click(233,389);
    CHECK(app.menu.page==ninslash::Menu::Online);
    click(935,208);
    CHECK(app.menu.creating && app.menu.editingRoom);
    app.inputFrame={};
    app.inputFrame.text="联机测试";
    app.UpdateInput(.01f);
    CHECK(app.menu.roomName=="联机测试");
    click(604,296);
    CHECK(app.menu.editingRoom);
    click(606,366);
    CHECK(app.menu.roomMap==ninslash::ArenaId::Baseplate);
    key(VK_ESCAPE);
    CHECK(!app.menu.creating && app.menu.page==ninslash::Menu::Online);
    click(473,296);
    CHECK(app.menu.address.focused);
    app.inputFrame={};
    app.inputFrame.text="invalid";
    app.UpdateInput(.01f);
    click(945,296);
    CHECK(app.menu.address.focused && !app.network.Connecting());
    key(VK_ESCAPE);
    CHECK(!app.menu.address.focused && app.menu.page==ninslash::Menu::Online);
    key(VK_ESCAPE);
    key('I');
    CHECK(app.menu.page==ninslash::Menu::Backpack);
    key(VK_ESCAPE);
    click(234,315);
    CHECK(app.menu.page==ninslash::Menu::Start);
    click(412,293);
    CHECK(ninslash::Generated(app.startMap));
    const auto first=app.startMap;
    key('R');
    CHECK(ninslash::Generated(app.startMap) && first!=app.startMap);
    click(719,67);
    app.inputFrame={};
    app.inputFrame.text="314159";
    app.UpdateInput(.01f);
    CHECK(!app.menu.editingSeed && int(app.startMap)==314159);
    click(926,67);
    CHECK(int(app.startMap)==764159);
    click(230,336);
    CHECK(app.difficulty==2);
    click(416,421);
    CHECK(app.trainingBots && app.difficulty==3);
    click(230,421);
    click(230,481);
    CHECK(app.startMap==ninslash::ArenaId::Baseplate && app.arena.id==ninslash::ArenaId::DM1);
    CHECK(app.time==0 && !app.trainingBots && app.allWeapons);
    click(233,594);
    CHECK(!app.home && !app.paused && app.arena.id==ninslash::ArenaId::Baseplate);
    CHECK(!app.aiLevel && app.bots.empty() && app.Owns(ninslash::Grenade) && app.shots.empty());
    app.kills=7;
    key(VK_ESCAPE);
    click(640,310);
    CHECK(app.home && app.canResume);
    key(VK_RETURN);
    CHECK(!app.home && !app.paused && app.kills==7);
    app.EnterHome(true);
    key(VK_ESCAPE);
    CHECK(app.menu.page==ninslash::Menu::Quit);
    key(VK_ESCAPE);
    CHECK(app.home && app.menu.page==ninslash::Menu::Home);
}

void FrozenScene()
{
    ninslash::App app;
    app.InitWorld();
    app.GrantAll();
    app.Select(ninslash::Grenade);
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
    CHECK(app.yaw==yaw && ninslash::LenSq(app.camEye-eye)==0 && !app.firstPerson);
    CHECK(app.weapon==ninslash::Grenade && app.shots.size()==1 && app.shots.front().life==shot.life);
    CHECK(app.hook.stage==hook.stage && ninslash::LenSq(app.hook.point-hook.point)==0);
    app.inputFrame.keysPressed[VK_ESCAPE]=true;
    app.UpdateInput(.1f);
    CHECK(!app.paused && app.time==time && app.inputFrame.mouseDx==0);
    app.UpdateInput(.01f);
    CHECK(app.time>time && app.yaw==yaw && !app.inputFrame.mouseDown[0]);
}

void PointerMenu()
{
    ninslash::App app;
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
    app.input.Shutdown();
    DestroyWindow(app.hwnd);
}

void AddressInput()
{
    ninslash::App app;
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
    CHECK(!field.focused && field.draft.empty() && app.menu.page==ninslash::Menu::Players);
    edit("",VK_ESCAPE);
    CHECK(!app.paused);
}

void MenuActions()
{
    ninslash::App app;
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
    click(900,169);
    CHECK(app.menu.page==ninslash::Menu::Armory);
    click(900,250);
    CHECK(app.menu.weapon==ninslash::Chainsaw && !app.Owns(ninslash::Chainsaw));
    click(1180,570);
    CHECK(!app.paused && app.weapon==ninslash::Chainsaw && app.ammo[ninslash::Chainsaw]==-1);
    app.inputFrame.keysPressed[VK_F9]=true;
    app.UpdateInput(.01f);
    CHECK(app.paused && app.menu.page==ninslash::Menu::Armory);
    click(1220,71);
    CHECK(app.menu.page==ninslash::Menu::Wardrobe);
    click(950,192); // topper
    click(1140,279); // horns
    CHECK(app.menu.draft.part[ninslash::Topper]==7 && app.outfit==ninslash::Outfit{});
    click(885,438); // red slider
    CHECK((app.menu.draft.rgb[ninslash::Topper]>>16)<2);
    click(885,579);
    CHECK(app.menu.draft==app.outfit);
    click(685,71);
    CHECK(app.menu.page==ninslash::Menu::Players);
    click(900,262);
    CHECK(app.menu.page==ninslash::Menu::Wardrobe && app.menu.botSlot==0);
    CHECK(app.menu.draft==app.BotOutfit(0));
    click(685,71);
    click(868,71);
    CHECK(app.menu.page==ninslash::Menu::Server);
    click(1420,71);
    CHECK(app.menu.page==ninslash::Menu::Settings);
#ifdef _WIN32
    const int weaponBeforeModeSwitch=app.weapon;
    CHECK(!app.switchMode);
    click(550,136);
    CHECK(app.switchMode && app.weapon==weaponBeforeModeSwitch);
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
    click(501,169);
    CHECK(!app.paused && app.spectator);
    CHECK(app.chat.LastSystem()=="你加入了旁观队伍");
    app.SetPaused(true);
    click(682,169);
    CHECK(!app.paused && !app.spectator);
    CHECK(app.chat.LastSystem()=="你重新加入了游戏");

    app.SetPaused(true);
    click(1050,71);
    CHECK(app.menu.page==ninslash::Menu::Vote);
    click(800,410);
    CHECK(app.menu.editingSeed);
    app.inputFrame={};
    app.inputFrame.text="764159";
    app.UpdateInput(.01f);
    CHECK(!app.menu.editingSeed && app.menu.target==764159);
    click(1050,71);
    click(625,190); // Current map is disabled.
    click(1380,344);
    CHECK(app.paused && !app.vote.active);
    click(625,238);
    click(1380,344);
    CHECK(!app.paused && app.vote.active && app.vote.type==ninslash::Proposal::Map);
    CHECK(app.vote.target==int(ninslash::ArenaId::DM1));
    CHECK(app.chat.LastSystem()=="你发起投票 · 更换地图：DM1");
    app.CastVote(false);
    CHECK(app.chat.LastSystem()=="投票未通过 · 更换地图：DM1（0 赞成，1 反对）");
    CHECK(!app.vote.active && app.arena.id==ninslash::ArenaId::Baseplate);

    app.SetPaused(true);
    click(1050,71);
    click(965,112);
    click(625,190);
    click(1380,393);
    CHECK(!app.paused && app.vote.active && app.vote.type==ninslash::Proposal::Kick && app.vote.target==0);
    app.CastVote(true);
    CHECK(app.bots[0].kicked);

    app.SetPaused(true);
    click(1050,71);
    click(1325,112);
    click(625,190); // First visible row now represents bot 1, not bot 0.
    click(1380,345);
    CHECK(!app.paused && app.vote.active && app.vote.type==ninslash::Proposal::Spectate && app.vote.target==1);
    app.CastVote(true);
    CHECK(app.bots[1].spectator);
}

void RosterChanges()
{
    // Exercise the real menu layout with synthetic peers, no connection.
    ninslash::App app;
    app.InitWorld();
    app.r.width=1920;
    app.r.height=1080;
    app.SetPaused(true);
    for(int id=51;id<=55;++id) {
        ninslash::Bot peer;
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
    CHECK(!app.paused && app.vote.active && app.vote.type==ninslash::Proposal::Kick && app.vote.target==0);
    app.SetPaused(true);
    click(1050,71);
    app.vote.choice=1;
    click(1100,239); // The other vote button is disabled once the vote is cast.
    CHECK(app.vote.active && app.vote.choice==1);
    app.vote.choice=0;
    click(1100,239);
    CHECK(!app.vote.active && !app.bots[0].kicked);
}

} // namespace

int main()
{
    CharacterCycle();
    HomeFlow();
    FrozenScene();
    PointerMenu();
    AddressInput();
    MenuActions();
    RosterChanges();
    std::puts("Pause checks passed");
}
