#include "Game.h"
#include "Preview.h"
#include "Showcase.h"
#include "PlayerText.h"
#include <shellapi.h>
#include <fstream>

namespace tee {
namespace {

// Film the same live fight from above and at the struck Tee. Save a
// simultaneous reverse angle without advancing simulation in between.
HRESULT FieldPreview(App &app,const std::filesystem::path &folder,std::ofstream &log)
{
    auto hr=app.r.Resize(768,432);
    if(FAILED(hr)) return hr;
    app.InitWorld(ArenaId::DM1);
    app.GrantShrine();
    app.inputFrame.keysPressed['R']=true;
    app.UpdateInput(1.f/120);
    app.inputFrame={};
    app.skipShrineCamera=true;
    log<<std::dec;
    for(int i=0;i<252;++i) {
        const float t=i/24.f;
        const auto &bot=app.bots[2];
        const V3 target=bot.spawn+Simulation::BodyOffset;
        const auto mix=app.ShrineMusic();
        const float a=.31f-.081f*t;
        if((i>=31 && i<61) || (i>=125 && i<153)) {
            const float angle=(i<61 ? i-45 : i-140)*.034f+(i<61 ? .25f : -.37f);
            app.r.View(target+V3{5.7f*std::sin(angle),1.38f,5.7f*std::cos(angle)},target);
        } else if(i>=100 && i<125) {
            app.r.View({9.1f,6,-9.5f+(i-100)*.35f},{17,4,2});
        } else if(i>=185) {
            app.r.View({-4.5f+.12f*(i-185),26.4f,-5.7f},app.player+V3{0,1,0});
        } else {
            app.r.View({64*std::sin(a),53,64*std::cos(a)},{0,16,0});
        }
        app.DrawScene(false);
        log<<i<<" "<<app.shrine.age<<" "<<app.arena.shards.size()<<" "<<app.kills<<" "
           <<mix.age<<" "<<mix.gain<<" "<<bot.health<<" "<<bot.alive<<" "
           <<(app.shrine.Active() ? app.r.cutVertices.size()/6 : 0)<<std::endl;
        hr=app.r.SaveFrame(folder/(std::to_string(i)+".png"));
        if(FAILED(hr)) return hr;
        if(i==46 || i==81) {
            if(i==46) app.r.View(target+V3{-5,1.2f,2.7f},target);
            else app.r.View({-42,53,46},{0,16,0});
            app.DrawScene(false);
            hr=app.r.SaveFrame(folder/("other-"+std::to_string(i)+".png"));
            if(FAILED(hr)) return hr;
        }
        for(int j=0;j<5;++j) {
            app.inputFrame={};
            app.inputFrame.keysPressed['R']=i==224 && j==0;
            app.UpdateInput(1.f/120);
        }
    }
    return S_OK;
}

// Start the shot with the Tee standing on an intact section of DM1 bridge.
// After staging, only simulation and R move the Tee and the map.
HRESULT ShardPreview(App &app,const std::filesystem::path &folder,std::ofstream &log)
{
    auto hr=app.r.Resize(768,432);
    if(FAILED(hr)) return hr;
    app.InitWorld(ArenaId::DM1);
    app.GrantShrine();
    app.inputFrame.keysPressed['R']=true;
    app.UpdateInput(1.f/120);
    app.inputFrame={};
    auto future=app.arena;
    auto d=app.shrine;
    d.age=Shrine::Open+.60f;
    future.AdvanceShards({&d,1},.02f);
    if(future.shards.empty()) return E_FAIL;
    const auto first=future.shards.front();
    app.skipShrineCamera=true;
    app.player=first.home;
    app.yaw=2.6f;
    app.UpdateCamera();
    log<<std::dec;
    for(int i=0;i<222;++i) {
        const auto mix=app.ShrineMusic();
        log<<i<<" "<<app.shrine.age<<" "<<app.arena.shards.size()<<" "<<app.grounded<<" "
           <<mix.age<<" "<<mix.gain<<" "<<app.player.y<<" "<<app.arena.Grounded(first.home)<<std::endl;
        const float a=.46f+i*.005f;
        // Don't let tracking hide the bob. Hold the camera height while
        // the shard hovers, then follow the drop back to the original hole.
        const float follow=std::clamp((app.player.y-first.home.y)*.60f,0.f,4.1f);
        const V3 target=first.home+V3{0,1+follow,0};
        app.r.View(target+V3{std::sin(a)*11,7.6f,std::cos(a)*11},target);
        app.DrawScene(false);
        hr=app.r.SaveFrame(folder/(std::to_string(i)+".png"));
        if(FAILED(hr)) return hr;
        for(int j=0;j<5;++j) {
            app.inputFrame={};
            app.inputFrame.keysPressed['R']=i==182 && j==0;
            app.UpdateInput(1.f/120);
        }
    }
    return S_OK;
}

// Exercise both R paths through the normal input loop, including the F7
// view from the low side of DM1's east bank. Keep the mix clock for muxing.
HRESULT ShrineCancelPreview(App &app,const std::filesystem::path &folder,std::ofstream &log)
{
    auto hr=app.r.Resize(640,360);
    if(FAILED(hr)) return hr;
    app.InitWorld(ArenaId::DM1);
    app.player={14.1f,0,-2.1f};
    app.yaw=-PI*.5f;
    app.pitch=-.24f;
    app.SetViewMode(3);
    app.UpdateCamera();
    log<<std::dec;
    for(int i=0;i<234;++i) {
        if((i==0 || i==42) && !app.GrantShrine()) return E_FAIL;
        for(int j=0;j<(i ? 5 : 1);++j) {
            app.inputFrame={};
            if(j==(i ? 4 : 0)) {
                app.inputFrame.keysPressed['R']=i==0 || i==14 || i==42 || i==198;
                app.inputFrame.keysDown['W']=i==52;
            }
            app.UpdateInput(1.f/120);
        }
        const auto mix=app.ShrineMusic();
        const auto pose=app.shrine.Pose();
        log<<i<<" "<<app.shrine.age<<" "<<app.arena.shrines.size()<<" "
           <<app.shrineOutros[0].Progress()<<" "<<mix.age<<" "<<mix.gain<<" "
           <<pose.base.x<<" "<<pose.base.y<<" "<<pose.base.z<<" "<<app.kills<<std::endl;
        app.DrawScene();
        hr=app.r.SaveFrame(folder/(std::to_string(i)+".png"));
        if(FAILED(hr)) return hr;
        if(i==188) {
            const V3 target=pose.base+V3{0,4,0};
            app.r.View(target+pose.z*21-pose.x*4+V3{0,5,0},target);
            app.DrawScene(false);
            hr=app.r.SaveFrame(folder/"wall.png");
            if(FAILED(hr)) return hr;
        }
    }
    return S_OK;
}

HRESULT ShrinePreview(App &app,const std::filesystem::path &folder,bool movie,bool intro,std::ofstream &log)
{
    const int w=intro ? 640 : movie ? 960 : 768;
    auto hr=app.r.Resize(w,w*9/16);
    if(FAILED(hr)) return hr;
    app.InitWorld(ArenaId::DM1);
    app.UpdateCamera();
    app.GrantShrine();
    log<<std::dec;
    app.inputFrame.keysPressed['R']=true;
    app.UpdateInput(1.f/120);
    app.inputFrame={};
    const int frames=intro ? 238 : movie ? 336 : 301;
    for(int i=0;i<frames;++i) {
        // Include a reverse camera pass to see the world anchor behind the caster.
        if(i==218 || i==288) {
            app.SetViewMode(i==218 ? 3 : 0);
            app.pitch=i==218 ? -.39f : -.12f;
            app.UpdateCamera();
        }
        // Stills also exercise a normal cancellation, and show the actual
        // rising mesh from the play camera while the caster sees the cut-in.
        if(!movie && (i==39 || i==62 || i==76 || i==87 || i==102 || i==128)) {
            const auto eye=app.r.eye,dir=app.r.cameraForward,up=app.r.cameraUp;
            const auto pose=app.shrine.Pose();
            V3 target=pose.base;
            target.y=app.shrine.platformY+2;
            app.r.View(target+pose.z*21-pose.x*2+V3{0,6,0},target);
            app.skipShrineCamera=true;
            app.DrawScene(false);
            hr=app.r.SaveFrame(folder/("rise-"+std::to_string(i)+".png"));
            if(FAILED(hr)) return hr;
            app.skipShrineCamera=false;
            app.r.View(eye,eye+dir,up);
        }
        constexpr int stills[]={5,14,18,23,28,31,33,36,38,39,42,46,48,54,62,69,76,80,86,93,
                                94,95,96,97,98,99,100,102,104,113,121,128,134,137,141,144,
                                148,150,153,156,160,165,174,177,181,183,186,192,201,211,
                                217,225,236,300};
        if(movie || std::binary_search(std::begin(stills),std::end(stills),i)) {
            app.DrawScene();
            log<<i<<"  "<<app.shrine.age<<"  "<<app.kills<<std::endl;
            hr=app.r.SaveFrame(folder/(std::to_string(i)+".png"));
            if(FAILED(hr)) return hr;
        }
        if(!movie && i==298) app.inputFrame.keysPressed['R']=true;
        for(int j=0;j<5;++j) {
            app.UpdateInput(1.f/120);
            app.inputFrame={};
        }
    }
    return S_OK;
}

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
        app.Select(item);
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
    const bool intro=mode==L"--shrine-intro";
    const bool movie=intro || mode==L"--shrine-clip";
    const bool cancel=mode==L"--shrine-cancel";
    const bool pieces=mode==L"--shrine-shards";
    const bool field=mode==L"--shrine-field";
    const bool shrine=movie || cancel || pieces || field || mode==L"--shrine";
    if(!full && !motion && !shrine && mode!=L"--capture") {
        LocalFree(args);
        return std::nullopt;
    }
    std::filesystem::path folder = argc>=3 ? args[2] : L"captures";
    const bool warp = argc>=4 && std::wstring_view(args[3])==L"--warp";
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
    if(SUCCEEDED(result))
        result=field ? FieldPreview(app,folder,log) :
               pieces ? ShardPreview(app,folder,log) :
               cancel ? ShrineCancelPreview(app,folder,log) :
               shrine ? ShrinePreview(app,folder,movie,intro,log) :
               motion ? RecordMotion(app,folder,log) : Gallery(app,folder,full,log);
    app.r.Shutdown();
    DestroyWindow(app.hwnd);
    return FAILED(result) ? 12 : 0;
}

} // namespace tee
