#include "Game.h"
#ifndef _WIN32
#include <unistd.h>
#endif

#include <cstdio>
#include <fstream>
#include <cstdlib>

// Exercise the normal input dispatcher without taking focus or opening a window.
void tee::App::DrawScene(bool) {}

namespace tee {
struct ConsoleTest {
    static std::string Display(const Console &console) { return console.Active().DisplayLine(); }
    static bool Logged(const Console &console,std::string_view value) {
        for(const auto &entry:console.Active().log)
            if(entry.text.find(value)!=std::string::npos) return true;
        return false;
    }
    static bool Stored(const Console &console,std::string_view value) {
        for(const auto &command:console.Active().history)
            if(command.find(value)!=std::string::npos) return true;
        return console.Active().draft.find(value)!=std::string::npos || console.Active().prefix.find(value)!=std::string::npos;
    }
};
} // namespace tee

namespace {
using namespace tee;

#define CHECK(condition) do { if(!(condition)) { \
    std::fprintf(stderr,"line %d: %s\n",__LINE__,#condition); std::exit(1); \
} } while(false)

void Send(App &app,std::string text={},int key=0)
{
    app.inputFrame={};
    app.inputFrame.text=std::move(text);
    if(key) app.inputFrame.keysPressed[key]=true;
    app.UpdateInput(.02f);
}

void Run(App &app,std::string command)
{
    Send(app,std::move(command),VK_RETURN);
}

void Editing()
{
    App app;
    app.InitWorld();
    Send(app,{},VK_F1);
    CHECK(app.console.open);
    auto &f=app.inputFrame;
    f={};
    f.mouseDx=700;
    f.mouseDown[0]=f.mouseDown[1]=true;
    f.keysPressed[VK_F5]=f.keysPressed['2']=true;
    f.keysDown['W']=true;
    app.UpdateInput(.12f);
    CHECK(app.time==0 && app.yaw==0 && !app.firstPerson && app.attackAge>1);
    CHECK(app.weapon==Hammer && !app.hook.Visible() && LenSq(app.player)==0);
    Run(app,"weapon 4");
    CHECK(app.weapon==Hammer && !app.Owns(Grenade));
    app.GrantAll();
    Send(app,"we",VK_TAB);
    Run(app,"4");
    CHECK(app.weapon==Grenade);
    Send(app,"weapon 1");
    Send(app,{},VK_UP);
    Send(app,{},VK_BACK);
    Run(app,"3");
    CHECK(app.weapon==Shotgun);
    Send(app,"weapon 2");
    Send(app,{},VK_UP);
    Send(app,{},VK_DOWN);
    Send(app,{},VK_RETURN);
    CHECK(app.weapon==Gun);
    Send(app,"!wepon 51",VK_HOME);
    Send(app,{},VK_DELETE);
    Send(app,{},VK_RIGHT);
    Send(app,{},VK_RIGHT);
    Send(app,"a");
    Send(app,{},VK_END);
    Send(app,{},VK_LEFT);
    Send(app,{},VK_DELETE);
    Send(app,{},VK_RETURN);
    CHECK(app.weapon==Rifle);
    Run(app,"volume 12");
    Run(app,"volume 25");
    Send(app,{},VK_UP);
    Send(app,{},VK_UP);
    Send(app,{},VK_RETURN);
    CHECK(std::abs(app.volume-.12f)<.001f);
    Run(app,"close");
    CHECK(!app.console.open);
    Send(app,{},VK_F1);
    Send(app,{},VK_ESCAPE);
    CHECK(!app.console.open && !app.paused);
    Send(app);
    CHECK(app.time>0);
}

void Commands()
{
    App app;
    app.InitWorld();
    Send(app,{},VK_F1);
    app.ammo[Grenade]=0;
    app.kills=5;
    app.health=1;
    Run(app,"  GiVe   ALL  ");
    CHECK(app.armor==0 && app.health==1 && app.ammo[Grenade]==0);
    Run(app,"zoom 5.5");
    Run(app,"volume 30");
    Run(app,"fps 1");
    Run(app,"mute");
    Run(app,"tune gravity 0.25");
    CHECK(app.rules.gravity==.5f && ConsoleTest::Logged(app.console,"Unknown command: tune"));
    Send(app,{},VK_F2);
    Run(app,"unit-test");
    CHECK(app.localAdmin && app.console.remote.mode==Console::Mode::Admin);
    Run(app,"tune gravity 0.25");
    Run(app,"tune gravity nan");
    CHECK(app.rules.gravity==.25f);
    Run(app,"tune gravity");
    CHECK(ConsoleTest::Logged(app.console,"gravity = 0.25"));
    Run(app,"tune_dump");
    CHECK(ConsoleTest::Logged(app.console,"hook_length = 380"));
    Run(app,"tune_reset");
    CHECK(app.rules==tuning::Rules{});
    Run(app,"mute_chat 2 30");
    CHECK(ConsoleTest::Logged(app.console,"Join a room first.") && app.muted);
    Run(app,"mute_chat 1 3601");
    Run(app,"unmute_chat 2 5");
    CHECK(ConsoleTest::Logged(app.console,"Usage: mute_chat") && ConsoleTest::Logged(app.console,"Usage: unmute_chat"));
    Run(app,"rcon_logout");
    CHECK(!app.localAdmin && app.console.remote.Locked());
    Send(app,{},VK_F1);
    Run(app,"sensitivity 1.5");
    Run(app,"weapon 4");
    for(const auto *bad:{"weapon 0","weapon 9","weapon 2x","volume -2","volume 101",
                         "volume 66 20","zoom nan","zoom inf","zoom 4.4","zoom 12",
                         "mute -1","fps false","sensitivity 0","sensitivity 6","reset now",
                         "echo volume 0","unknown","weapon 1; reset"})
        Run(app,bad);
    CHECK(app.weapon==Grenade && app.kills==5);
    app.hook.stage=HookLine::Stage::Attached;
    app.player.x=4;
    Run(app,"respawn");
    CHECK(app.kills==5 && app.hook.Visible() && app.player.x==4 && app.weapon==Grenade);
    for(int n=0;n<160;++n) Run(app,"echo ...");
    Send(app,{},VK_PRIOR);
    Send(app,{},VK_NEXT);
    Run(app,"clear");
    Run(app,"help zoom");
    Run(app,"status");
    CHECK(ConsoleTest::Logged(app.console,"Bot #101"));
    Run(app,"reset");
    CHECK(app.kills==5 && app.console.open && app.showFps && app.muted);
    CHECK(app.cameraDistance==5.5f && std::abs(app.volume-.3f)<.001f);
    CHECK(std::abs(app.sensitivity-.0048f)<.00001f);
    Run(app,"mute 0");
    Run(app,"fps 0");
    CHECK(!app.muted && !app.showFps);
    Send(app,{},VK_F1);
    CHECK(!app.console.open);
}

void ConnectionInput()
{
    App app;
    app.InitWorld();
    Send(app,{},VK_F1);
    Run(app,"help connect");
    CHECK(ConsoleTest::Logged(app.console,"connect [IPv4[:port]]"));
    Run(app,"volume 37");
    // Only invalid inputs: offline tests must never attempt a room connection.
    constexpr auto invalid="192.0.2.17:65536";
    Send(app,std::string("  CoNnEcT   ")+invalid);
    Send(app,{},VK_TAB);
    Send(app,{},VK_UP);
    CHECK(!ConsoleTest::Stored(app.console,invalid));
    Send(app,{},VK_RETURN);
    CHECK(!app.network.Connecting() && !app.network.Connected());
    CHECK(ConsoleTest::Logged(app.console,">  connect"));
    CHECK(ConsoleTest::Logged(app.console,"Usage: connect [IPv4[:port]]"));
    CHECK(!ConsoleTest::Logged(app.console,invalid));
    CHECK(!ConsoleTest::Stored(app.console,invalid));
    Send(app,{},VK_UP);
    CHECK(ConsoleTest::Display(app.console)=="volume 37");
    Send(app,{},VK_DOWN);
    Send(app,"conn",VK_TAB);
    CHECK(ConsoleTest::Display(app.console)=="connect ");
    Run(app,"999.1.2.3");
    CHECK(!app.network.Connecting() && !app.network.Connected());
    CHECK(!ConsoleTest::Logged(app.console,"999.1.2.3"));
    CHECK(!ConsoleTest::Stored(app.console,"999.1.2.3"));
}

void Administration()
{
    App app;
    app.InitWorld();
    Send(app,{},VK_F1);
    Run(app,"volume 32");
    constexpr auto secret="NotARealPassword9";
    Send(app,std::string("  RcOn_AuTh ")+secret);
    CHECK(ConsoleTest::Display(app.console)=="  RcOn_AuTh "+std::string(std::string_view(secret).size(),'*'));
    Send(app,{},VK_HOME);
    Send(app,{},VK_BACK); // Cannot remove the separator and expose the input.
    Send(app,{},VK_TAB);
    Send(app,{},VK_UP);
    CHECK(ConsoleTest::Display(app.console).find(secret)==std::string::npos);
    Send(app,{},VK_RETURN);
    CHECK(!ConsoleTest::Logged(app.console,secret));
    CHECK(!ConsoleTest::Stored(app.console,secret));
    Send(app,{},VK_UP);
    CHECK(ConsoleTest::Display(app.console)=="volume 32");
    Send(app,{},VK_DOWN);

    Run(app,"rcon_auth unit-test");
    CHECK(!app.localAdmin && ConsoleTest::Logged(app.console,"Use F2"));
    Send(app,{},VK_F2);
    CHECK(app.console.remoteActive && app.console.open && app.console.remote.Locked());
    Send(app,secret);
    Send(app,{},VK_UP);
    Send(app,{},VK_TAB);
    CHECK(ConsoleTest::Display(app.console)==std::string(std::string_view(secret).size(),'*'));
    Send(app,{},VK_F1);
    CHECK(ConsoleTest::Display(app.console).empty() && !app.console.remoteActive);
    Send(app,{},VK_F2);
    CHECK(ConsoleTest::Display(app.console).empty());
    Run(app,secret);
    CHECK(!app.localAdmin && ConsoleTest::Logged(app.console,"RCON rejected."));
    CHECK(!ConsoleTest::Logged(app.console,secret) && !ConsoleTest::Stored(app.console,secret));
    app.StartVote(Proposal::Map,int(ArenaId::DM1));
    CHECK(app.vote.active);
    Run(app,"force_vote yes");
    Run(app,"force_vote no");
    Run(app,"map dm1");
    Run(app,"kick 101");
    Run(app,"give all");
    CHECK(app.vote.active && app.arena.id==ArenaId::Baseplate);
    CHECK(!app.bots.front().kicked && app.bots.front().alive && app.armor==0);
    Run(app,"rcon_auth unit-test");
    CHECK(app.localAdmin && !ConsoleTest::Stored(app.console,"unit-test"));
    Send(app,"ki",VK_TAB);
    CHECK(ConsoleTest::Display(app.console)=="kick ");
    Send(app,{},VK_F1);
    CHECK(!ConsoleTest::Logged(app.console,"RCON rejected."));
    Run(app,"give all");
    CHECK(app.armor==0);
    Send(app,"ki",VK_TAB);
    CHECK(ConsoleTest::Display(app.console)=="ki");
    Send(app,{},VK_F2);
    Run(app,"give all");
    CHECK(app.armor==10);
    Run(app,"volume 75");
    CHECK(ConsoleTest::Logged(app.console,"Unknown command: volume"));
    Send(app,{},VK_UP);
    CHECK(ConsoleTest::Display(app.console)=="volume 75");
    Send(app,{},VK_DOWN);
    for(auto command:{"kick 0","kick 9","kick 105","kick 1; reset","force_vote true",
                      "map","reset extra","give all now","rcon_logout now"}) {
        Run(app,"clear");
        Run(app,command);
        CHECK(ConsoleTest::Logged(app.console,"Usage: "));
    }
    Run(app,"clear");
    Run(app,"map 999");
    CHECK(ConsoleTest::Logged(app.console,"Map not installed.") && app.arena.id==ArenaId::Baseplate);
    app.bots[0].kicked=true;
    app.bots[1].peerId=7;
    Run(app,"clear");
    Run(app,"status");
    CHECK(ConsoleTest::Logged(app.console,"Player #7"));
    CHECK(!ConsoleTest::Logged(app.console,"Bot #101"));
    CHECK(ConsoleTest::Logged(app.console,"Bot #103"));
    app.DisconnectRoom();
    CHECK(!app.localAdmin && app.console.remote.Locked() && ConsoleTest::Display(app.console).empty());
    CHECK(!ConsoleTest::Logged(app.console,"Bot #103") && !ConsoleTest::Stored(app.console,"status"));
    app.console.remote.SetMode(Console::Mode::Pending);
    Run(app,"do-not-record");
    app.console.RemoteNotice("RCON authenticated.");
    CHECK(!app.console.remote.Locked() && !ConsoleTest::Stored(app.console,"do-not-record"));
    app.console.RemoteNotice("RCON logged out.");
    CHECK(app.console.remote.Locked());
    Send(app,{},VK_F2);
    CHECK(!app.console.open);
}

void Graphics()
{
    App app;
    app.InitWorld();
    app.profile.name="Fixture";
    Send(app,{},VK_F1);
    auto rules=app.rules;
    Run(app,"fov 105");
    Run(app,"zoom 11");
    Run(app,"fps 0");
    for(auto command:{"fov 44","fov 106","fov nan","fov inf","zoom 3","fps 5","fov","zoom","fps"})
        Run(app,command);
    CHECK(app.r.fovDegrees==105 && app.cameraDistance==11 && !app.showFps);
    CHECK(ConsoleTest::Logged(app.console,"fov = 105.00") && ConsoleTest::Logged(app.console,"default 6.75"));
    app.SaveSettings();
    App loaded;
    loaded.InitWorld();
    loaded.LoadSettings();
    CHECK(loaded.r.fovDegrees==105 && loaded.cameraDistance==11 && !loaded.showFps);
    Run(app,"volume 12");
    Run(app,"gfx_reset");
    CHECK(app.showFps && app.cameraDistance==6.75f && app.r.fovDegrees==56);
    CHECK(app.volume==.12f && app.rules==rules);
    app.SetSpectator(true);
    Run(app,"zoom 4.65");
    Run(app,"fov 45");
    CHECK(app.cameraDistance==4.65f && app.r.fovDegrees==45);
}

void ActivityLog()
{
    App app;
    app.InitWorld();
    app.profile.name="Fixture";
    Send(app,{},VK_F1);
    CHECK(ConsoleTest::Logged(app.console,"房间、网络、加入游戏和聊天事件"));
    app.console.Notice("服务器列表请求：UDP 127.0.0.1:21453");
    app.console.Notice("服务器列表响应：收到 1 个房间");
    CHECK(ConsoleTest::Logged(app.console,"服务器列表请求") &&
          ConsoleTest::Logged(app.console,"收到 1 个房间"));
    app.console.Close();
    app.chat.open=true;
    app.inputFrame={};
    app.inputFrame.text="本地聊天日志";
    app.inputFrame.keysPressed[VK_RETURN]=true;
    app.chat.Update(app,.02f);
    CHECK(ConsoleTest::Logged(app.console,"聊天  你：本地聊天日志"));
}

} // namespace

int main()
{
    namespace fs=std::filesystem;
#ifdef _WIN32
    const auto pid=GetCurrentProcessId();
#else
    const auto pid=getpid();
#endif
    const auto root=fs::temp_directory_path()/("Tee3D-Console-"+std::to_string(pid));
    CHECK(fs::create_directory(root));
#ifdef _WIN32
    CHECK(SetEnvironmentVariableW(L"LOCALAPPDATA",root.c_str()));
#else
    CHECK(setenv("XDG_CONFIG_HOME",root.c_str(),1)==0);
    CHECK(setenv("XDG_DATA_HOME",root.c_str(),1)==0);
    CHECK(setenv("HOME",root.c_str(),1)==0);
#endif
    CHECK(fs::create_directories(root/"Tee3D/Admin"));
    std::ofstream(root/"Tee3D/Admin/rcon.sha256")<<"dd9b0a54b1bf516c3ea049610ed00ae8c03e311de3349e736282d5bc4b1fca59";
    Editing();
    Commands();
    ConnectionInput();
    Administration();
    Graphics();
    ActivityLog();
    fs::remove(root/"Tee3D/client.cfg");
    fs::remove(root/"Tee3D/Admin/rcon.sha256");
    fs::remove(root/"Tee3D/Admin");
    fs::remove(root/"Tee3D");
    fs::remove(root);
    std::puts("Console checks passed");
}
