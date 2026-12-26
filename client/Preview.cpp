#include "Game.h"
#include "Localization.h"
#include "Preview.h"
#include "Benchmark.h"
#include "Motion.h"
#include "Showcase.h"
#include "PlayerText.h"
#include "SystemNotice.h"
#include <shellapi.h>
#include <fstream>

namespace tee {
namespace {

HRESULT Gallery(App &app, const std::filesystem::path &folder, bool full, std::ofstream &log)
{
    auto shot = [&](const char *file, bool hud = true) {
        app.DrawScene(hud);
        const HRESULT hr = app.r.SaveFrame(folder/file);
        log << file << ": " << std::hex << hr << std::endl;
        return hr;
    };
    auto reset = [&] {
        app.InitWorld();
        app.GrantAll(); // Exercise all props in the non-interactive gallery.
        app.time = .4f;
        app.UpdateCamera();
    };
    reset();
    HRESULT hr = shot("arena.png");
    if(FAILED(hr) || !full) return hr;

#define CAPTURE(call) do { hr=(call); if(FAILED(hr)) return hr; } while(false)
    app.inputFrame.keysPressed[VK_ESCAPE]=true;
    app.UpdateInput(1.f/120);
    CAPTURE(shot("pause.png"));
    app.inputFrame.keysPressed[VK_ESCAPE]=true;
    app.UpdateInput(1.f/120);
    CAPTURE(app.r.Resize(1280,720));
    app.bots.clear();
    app.pickups.clear();
    app.UpdateCamera();
    app.r.View({0,1.42f,-4.65f},{0,1.14f,0});
    CAPTURE(shot("front.png",false));
    app.r.View({-4.34f,1.69f,-2.55f},{0,1.12f,0});
    CAPTURE(shot("side.png",false));
    for(int k=0;k<2;++k) {
        app.Fire();
        for(const char* pose:{"wind","sweep","follow"}) {
            for(int i=0;i<8;++i) app.UpdateInput(1.f/120);
            app.r.View({1.44f,2.22f,6.22f},{0,1.14f,0});
            const std::string file=std::string(pose)+std::to_string(k)+".png";
            CAPTURE(shot(file.c_str(),false));
        }
        for(int i=0;i<25;++i) app.UpdateInput(1.f/120);
    }

    reset();
    app.inputFrame.keysPressed[VK_F5] = true;
    app.UpdateInput(1.f/120);
    app.inputFrame = {};
    CAPTURE(shot("first-person.png"));
    for(int item=Gun;item<WeaponCount;++item) {
        if(item==Ninja) app.GiveNinja(); else app.Select(item);
        const std::string file = "first-" + std::to_string(item+1) + ".png";
        CAPTURE(shot(file.c_str()));
    }

    reset();
    app.Select(Gun);
    CAPTURE(shot("sidearm.png"));
    app.Fire();
    for(int i=0;i<15;++i) app.UpdateInput(1.f/120);
    CAPTURE(shot("hit.png"));
    auto advance = [&](int ticks) {
        for(int i=0;i<ticks;++i) app.UpdateInput(1.f/120);
    };
    reset();
    app.Select(Grenade);
    app.Fire();
    advance(11);
    CAPTURE(shot("grenade.png"));
    for(int i=0;i<240 && !app.shots.empty();++i) advance(1);
    advance(12);
    CAPTURE(shot("burst.png"));
    advance(12);
    CAPTURE(shot("shockwave.png"));
    app.r.View({10,6,-9},{0,1,-9});
    CAPTURE(shot("burst-side.png",false));
    advance(23);
    CAPTURE(shot("smoke.png"));
    reset();
    app.Select(Grenade);
    app.pitch=-.37f;
    app.UpdateCamera();
    app.Fire();
    for(int i=0;i<120 && !app.shots.empty();++i) advance(1);
    advance(19);
    CAPTURE(shot("burst-ground.png"));
    reset();
    app.bots.clear();
    app.pickups.clear();
    app.pitch=-.44f;
    app.Select(Rifle);
    app.UpdateCamera();
    app.Fire();
    advance(11);
    CAPTURE(shot("laser-in.png"));
    advance(12);
    CAPTURE(shot("laser.png"));
    app.r.View({11,2.5f,-6.4f},{0,1.2f,-6.4f});
    CAPTURE(shot("laser-side.png",false));
    reset();
    app.firstPerson=true;
    app.pitch=-.23f;
    app.Select(Rifle);
    app.UpdateCamera();
    app.Fire();
    advance(22);
    CAPTURE(shot("laser-first.png"));
    reset();
    app.Select(Rifle);
    app.inputFrame.mouseDown[0] = true;
    for(int i=0;i<176;++i) app.UpdateInput(1.f/120);
    app.inputFrame = {};
    CAPTURE(shot("frag.png"));
    app.scoreboard = true;
    CAPTURE(shot("scoreboard.png"));
    reset();
    app.inputFrame.mouseDown[1] = true;
    for(int i=0;i<10;++i) app.UpdateInput(1.f/120);
    CAPTURE(shot("hook-flying.png"));
    for(int i=0;i<12;++i) app.UpdateInput(1.f/120);
    CAPTURE(shot("hook.png"));
    const auto allTargets=app.bots;
    const auto allItems=app.pickups;
    app.bots.resize(1);
    app.pickups.clear();
    app.r.View({-9.4f,2.38f,-3.1f},{0,1.04f,-4.63f});
    CAPTURE(shot("hook-side.png",false));
    app.bots=allTargets;
    app.pickups=allItems;
    app.inputFrame.keysPressed[VK_F5] = true;
    app.UpdateInput(1.f/120);
    CAPTURE(shot("hook-first.png"));
    reset();
    app.pitch=-.43f;
    app.inputFrame.mouseDown[1]=true;
    for(int i=0;i<16;++i) app.UpdateInput(1.f/120);
    CAPTURE(shot("hook-floor.png"));
    reset();
    app.Select(Grenade);
    app.inputFrame.mouseDy=-750;
    app.UpdateInput(1.f/60);
    CAPTURE(shot("look-up.png"));
    app.inputFrame={};
    app.pitch=.82f;
    app.UpdateInput(1.f/120);
    CAPTURE(shot("look-high.png"));
    app.pitch=.62f;
    app.UpdateCamera();
    CAPTURE(shot("fade.png"));
    app.pitch=-PI/2;
    app.UpdateInput(1.f/120);
    CAPTURE(shot("feet.png"));
    app.Fire();
    advance(28);
    CAPTURE(shot("blast-jump.png"));
    reset();
    app.player=app.bots[0].pos-V3{0,0,1.74f};
    app.pitch=.2f;
    app.UpdateCamera();
    CAPTURE(shot("behind.png"));
    reset();
    app.inputFrame.keysDown[VK_CONTROL]=true;
    app.inputFrame.wheel=4*WHEEL_DELTA;
    app.UpdateInput(1.f/60);
    CAPTURE(shot("zoom.png"));
    app.inputFrame={};
    app.inputFrame.mouseDy=740;
    app.UpdateInput(1.f/60);
    CAPTURE(shot("look-down.png"));

    CAPTURE(app.r.Resize(960,600));
    reset();
    app.inputFrame.keysPressed[VK_SPACE] = true;
    app.UpdateInput(.01f);
    app.inputFrame = {};
    app.inputFrame.keysDown['D'] = true;
    for(int i=0;i<32;++i) app.UpdateInput(1.f/120);
    CAPTURE(shot("jump.png"));
    app.inputFrame={};
    app.inputFrame.keysPressed[VK_SPACE]=true;
    advance(1);
    app.inputFrame={};
    advance(7);
    CAPTURE(shot("double-jump.png"));
    advance(240);
    CAPTURE(shot("landed.png"));
    CAPTURE(app.r.Resize(1920,1080));
    reset();
    CAPTURE(shot("arena-1080p.png"));
    app.InitWorld(ArenaId::DM1);
    app.UpdateCamera();
    CAPTURE(shot("dm1.png"));
    app.r.View({-1,32,74},{-.5f,18,0});
    CAPTURE(shot("dm1-overview.png",false));
    app.r.View({33,52,65},{-.5f,18,0});
    CAPTURE(shot("dm1-depth.png",false));
    app.UpdateCamera();
    app.SetPaused(true);
    app.profile.Edit();
    CAPTURE(shot("first-run.png"));
    app.profile.open=false;
    app.profile.name="星河";
    CAPTURE(shot("dm1-esc.png"));
    app.menu.page=Menu::Vote;
    app.menu.category=1;
    app.menu.target=1;
    CAPTURE(shot("vote-menu.png"));
    app.menu.page=Menu::Players;
    CAPTURE(shot("players.png"));
    app.menu.page=Menu::Server;
    CAPTURE(shot("server.png"));
    app.menu.page=Menu::Settings;
    CAPTURE(shot("settings.png"));
    app.SetPaused(false);
    CAPTURE(shot("dm1-names.png"));
    app.SetSpectator(true);
    CAPTURE(shot("join-spectators.png"));
    app.following=0;
    app.followFirst=true;
    app.UpdateCamera();
    CAPTURE(shot("spectate.png"));
    app.SetSpectator(false);
    CAPTURE(shot("rejoin-play.png"));
    app.chat={};
    app.followFirst=false;
    CAPTURE(app.r.Resize(1280,720));
    app.StartVote(Proposal::Map,0);
    CAPTURE(shot("vote.png"));
    app.CastVote(false);
    CAPTURE(shot("vote-chat.png"));
    app.chat={};
    app.inputFrame.keysDown[VK_SHIFT]=true;
    app.inputFrame.mouseDy=-130;
    advance(1);
    CAPTURE(shot("emote-wheel.png"));
    app.inputFrame={};
    advance(22);
    CAPTURE(shot("emote.png"));
    app.SetConsole(true);
    app.inputFrame.text="status";
    app.inputFrame.keysPressed[VK_RETURN]=true;
    advance(1);
    app.inputFrame={};
    app.inputFrame.text="se";
    advance(1);
    CAPTURE(shot("console.png"));
    app.SetConsole(false);
    app.inputFrame.keysPressed['T']=true;
    advance(1);
    app.inputFrame.text="大家好，中央桥集合！";
    advance(1);
    CAPTURE(shot("chat.png"));
    app.inputFrame.keysPressed[VK_RETURN]=true;
    advance(1);
    app.inputFrame={};
    CAPTURE(shot("chat-bubble.png"));
    app.chat.System("「小风」 #2 加入了游戏");
    app.chat.System("「阿岚」 #3 被禁言 60 秒");
    app.chat.System("「夜空」 #4 被踢出了房间");
    app.chat.System("「青禾」 #5 退出了游戏");
    CAPTURE(shot("system-chat.png"));
    app.chat={};
    app.emotes={};
    app.effects.clear();
    app.messageTime=0;
    app.SetViewMode(2);
    app.UpdateCamera();
    CAPTURE(shot("shoulder.png"));
    app.SetViewMode(3);
    app.UpdateCamera();
    CAPTURE(shot("front-view.png"));
    app.SetViewMode(0);
    app.UpdateCamera();
    app.SetSpectator(true);
    app.inputFrame.keysPressed[VK_RIGHT]=true;
    advance(1);
    CAPTURE(shot("follow.png"));
    app.SetSpectator(false);
    reset();
    app.bots[1].peerId=2;
    app.peerNames[2]="夏天";
    app.bots[3].peerId=3;
    app.peerNames[3]="小风";
    app.bots[3].typing=true;
    app.chat.System("「小风」 #3 加入了游戏");
    app.chat.Receive(2,playertext::Encode("要不要来一局？"),"夏天");
    CAPTURE(shot("chat-players.png"));
    app.chat={};
    app.bots[3].typing=false;
    const auto original=app.bots[2];
    app.bots[2].pos=Lerp(app.camEye,app.player+app.BodyOffset,.5f)-app.BodyOffset;
    app.UpdateCamera();
    CAPTURE(shot("occluded.png"));
    app.bots[2]=original;
    app.UpdateCamera();
    app.Select(Shotgun);
    app.Fire();
    advance(2);
    CAPTURE(shot("scatter.png"));
#undef CAPTURE
    return S_OK;
}

HRESULT HammerPreview(App &app,const std::filesystem::path &folder)
{
    HRESULT hr=app.r.Resize(640,480);
    if(FAILED(hr)) return hr;
    app.InitWorld();
    app.bots.clear();
    app.pickups.clear();
    app.player={0,3,0};
    app.grounded=false;
    for(int i=-1;i<=1;++i) {
        app.pitch=i*PI/2;
        app.UpdateCamera();
        // The fixed side camera is outside the player even when the
        // gameplay camera would fade the body for a vertical aim.
        app.bodyOpacity=1.f;
        for(bool strike:{false,true}) {
            app.attackAge=strike ? motion::StrikeTime : 100.f;
            app.r.View({-7,4.15f,-2.6f},{0,4,0});
            app.DrawScene(false);
            const std::string name=i<0 ? "down" : i>0 ? "up" : "flat";
            hr=app.r.SaveFrame(folder/(name+(strike ? "-strike.png" : "-rest.png")));
            if(FAILED(hr)) return hr;
        }
    }
    return S_OK;
}

HRESULT CreditsPreview(App &app,const std::filesystem::path &folder)
{
    HRESULT hr=app.r.Resize(960,600);
    if(FAILED(hr)) return hr;
    app.InitWorld(ArenaId::DM1);
    app.UpdateCamera();
    app.SetPaused(true);
    for(auto page:{Menu::About,Menu::ConfirmCredits}) {
        app.menu.page=page;
        app.DrawScene();
        hr=app.r.SaveFrame(folder/(page==Menu::About ? "about.png" : "confirm.png"));
        if(FAILED(hr)) return hr;
    }
    app.EnterCredits();
    app.DrawScene();
    hr=app.r.SaveFrame(folder/"island.png");
    if(FAILED(hr)) return hr;
    auto &scene=app.credits->scene;
    int index=0;
    for(const auto &ex:Credits::exhibits) {
        const V3 dir=Normalize(ex.position-scene.arena.spawn);
        scene.yaw=std::atan2(dir.x,-dir.z);
        scene.player=ex.position-dir*3.6f;
        scene.firstPerson=true;
        scene.pitch=.03f;
        app.UpdateInput(.01f);
        app.DrawScene();
        hr=app.r.SaveFrame(folder/(std::to_string(index++)+".png"));
        if(FAILED(hr)) return hr;
    }
    return S_OK;
}

HRESULT BrowserPreview(App &app,const std::filesystem::path &folder)
{
    app.InitWorld(ArenaId::DM1);
    app.UpdateCamera();
    app.SetPaused(true);
    app.menu.page=Menu::Browser;
    app.browser.Refresh(ServerAddress::Master());
    const auto deadline=GetTickCount64()+8000;
    while(app.browser.State()==ServerBrowser::Status::Loading && GetTickCount64()<deadline) {
        app.browser.Poll();
        Sleep(10);
    }
    app.DrawScene();
    return app.r.SaveFrame(folder/"browser.png");
}

} // namespace

// The same executable, simulation, draw calls, and WIC image path as the
// interactive app. Never requests focus or initializes Raw Input.
std::optional<int> RunPreviewIfRequested(HINSTANCE instance)
{
    int argc = 0;
    LPWSTR *args = CommandLineToArgvW(GetCommandLineW(),&argc);
    if(!args) return std::nullopt;
    const std::wstring_view mode=argc>1 ? args[1] : L"";
    const bool full=mode==L"--gallery";
    const bool motion=mode==L"--motion";
    const bool ninjaReplay=motion && argc>=4 && std::wstring_view(args[3])==L"ninja";
    const bool benchmark=mode==L"--benchmark";
    const bool browser=mode==L"--capture-browser";
    const bool ninja=mode==L"--capture-ninja";
    const bool hammer=mode==L"--capture-hammer";
    const bool credits=mode==L"--capture-credits";
    const bool start=mode==L"--capture-start";
    const bool english=mode==L"--capture-english";
    if(!full && !motion && !benchmark && !browser && !ninja && !hammer && !credits && !start && !english && mode!=L"--capture") {
        LocalFree(args);
        return std::nullopt;
    }
    std::filesystem::path folder = argc>=3 ? args[2] : L"captures";
    const bool warp = argc>=4 && std::wstring_view(args[argc-1])==L"--warp";
    LocalFree(args);
    std::error_code ec;
    std::filesystem::create_directories(folder,ec);
    if(ec) return 10;
    std::ofstream log(folder/"capture.log");
    App app;
    app.hwnd = CreateWindowExW(0,L"STATIC",L"Render check",WS_POPUP|WS_DISABLED,
                               0,0,1440,900,nullptr,nullptr,instance,nullptr);
    if(!app.hwnd) return 11;
    HRESULT result = app.r.Init(app.hwnd,1440,900,warp);
    log << "Init: " << std::hex << result << " " << app.r.error << std::endl;
    if(SUCCEEDED(result)) {
        if(english) {
            if(!i18n::Load(app.r.resourceRoot/"languages"/"en.txt")) result=E_FAIL;
            i18n::English(true);
            app.InitWorld(ArenaId::DM1);
            app.UpdateCamera();
            app.start.Open(app);
            app.profile.Edit();
            auto save=[&](const char *name) {
                if(FAILED(result)) return;
                app.DrawScene();
                result=app.r.SaveFrame(folder/name);
            };
            save("profile.png");
            app.profile.open=false;
            app.profile.name="本地游戏";
            save("start.png");
            app.start={};
            app.menu.page=Menu::Settings;
            save("settings.png");
            app.menu.page=Menu::About;
            save("about.png");
            app.SetPaused(false);
            app.UpdateCamera();
            app.chat.System(SystemNotice{SystemNotice::Rename,2,"服务器列表",0,"本地游戏"}.Render(i18n::Format));
            app.chat.Receive(2,playertext::Encode("服务器列表 {0} / 本地游戏"),"本地游戏");
            app.killFeed.Receive("frag 1 2 101 1 "+playertext::Encode("本地游戏")+" -");
            app.vote={true,Proposal::Map,int(ArenaId::Baseplate),14.f};
            app.SetMessage(Simulation::Feedback::Refill,Grenade);
            save("hud.png");
            app.messageTime=0;
            app.vote={};
            app.scoreboard=true;
            save("scoreboard.png");
            app.scoreboard=false;
            app.SetSpectator(true);
            save("spectator.png");
            app.following=0;
            app.followOrbit=2;
            app.UpdateCamera();
            save("watching.png");
            if(SUCCEEDED(result)) result=app.r.Resize(800,500);
            app.chat.System(SystemNotice{SystemNotice::Rename,2,"WWWWWWWWWWWWWWWW",0,
                                         "本地游戏{0}本地游戏{1}"}.Render(i18n::Format));
            save("compact.png");
            app.SetConsole(true);
            save("console.png");
        }
        else if(ninja) {
            app.InitWorld(ArenaId::DM1);
            app.pickups.back().visible=true;
            auto save=[&](const char *file) {
                if(FAILED(result)) return;
                app.UpdateCamera();
                app.DrawScene();
                result=app.r.SaveFrame(folder/file);
            };
            save("pickup.png");
            app.GiveNinja();
            save("ninja.png");
            app.SetViewMode(3);
            save("front.png");
            if(SUCCEEDED(result)) {
                const V3 center=app.player+Simulation::BodyOffset;
                app.r.View(center+app.Forward()*3.2f+app.Right()*3.1f+V3{0,1,0},center);
                app.DrawScene(false);
                result=app.r.SaveFrame(folder/"angle.png");
            }
            app.SetViewMode(1);
            save("first.png");
            app.SetViewMode(0);
            app.Fire();
            for(int i=0;i<4;++i) app.Step(.02f);
            save("dash.png");
            app.Step(.02f);
            app.Step(.02f);
            save("strike.png");
            app.SetViewMode(1);
            save("slash.png");
            app.SetViewMode(0);
            app.r.View(app.player+V3{6,2,1},app.player+Simulation::BodyOffset);
            if(SUCCEEDED(result)) {
                app.DrawScene(false);
                result=app.r.SaveFrame(folder/"side.png");
            }
            app.Step(.02f);
            app.Step(.02f);
            save("follow.png");
            app.ninja.remaining=.01f;
            app.Step(.02f);
            save("expired.png");
        }
        else if(hammer) result=HammerPreview(app,folder);
        else if(credits) result=CreditsPreview(app,folder);
        else if(start) {
            app.InitWorld(ArenaId::DM1);
            app.UpdateCamera();
            app.profile.name="Tee";
            app.start.Open(app);
            app.DrawScene();
            result=app.r.SaveFrame(folder/"start.png");
        }
        else if(benchmark) result=RunBenchmark(app,folder,log);
        else if(browser) result=BrowserPreview(app,folder);
        else result=motion ? RecordMotion(app,folder,log,ninjaReplay) : Gallery(app,folder,full,log);
    }
    app.r.Shutdown();
    DestroyWindow(app.hwnd);
    return FAILED(result) ? 12 : 0;
}

} // namespace tee
