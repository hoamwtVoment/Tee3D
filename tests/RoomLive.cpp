#include "Game.h"
#include "Localization.h"
#include "PlayerText.h"
#include "RoomPin.h"
#include "Transport.h"
#include "SnapshotDelta.h"
#include <cstdio>
#include <fstream>
#include <thread>
#include <chrono>

void tee::App::DrawScene(bool) {}
using namespace tee;

// A single idle client. No votes, admin commands, or room mutations.
static int MeasureStream(bool delta,bool udp=false,bool fallback=false)
{
    using Clock=std::chrono::steady_clock;
    auto start=Clock::now();
    Transport room;
    std::string message;
    if(!room.Connect(ServerAddress::Load()) || !room.Receive(message) ||
       !message.starts_with("hello ")) return 21;
    const auto joined=Clock::now();
    wire::SnapshotDelta decoder;
    if(udp && !room.StartRealtime(message[6]-'0')) return 26;
    if(!udp && delta && !room.Send("i delta1")) return 24;
    auto previous=joined;
    std::vector<double> gaps;
    size_t bytes=0;
    int late=0;
    auto next=joined;
    int sequence=0;
    size_t before=0,after=0;
    bool tcpWindow=false;
    for(int i=0;i<251;++i) {
        if(udp) {
            while(true) {
                if(Clock::now()-joined>std::chrono::seconds(12)) return 27;
                if(Clock::now()>=next) {
                    auto line="i 0 0 0 -1 0 0 6.75 "+std::to_string(++sequence);
                    // Withhold UDP inputs and acknowledgements on this client
                    // only; the room should switch to TLS and later recover.
                    if(fallback && i>=55 && i<130) {
                        if(!room.Send(line)) return 23;
                    } else if(!room.SendInput(line)) return 23;
                    next+=std::chrono::milliseconds(20);
                }
                const auto wait=std::chrono::ceil<std::chrono::milliseconds>(next-Clock::now());
                const int got=room.Next(message,int(wait.count()));
                if(got<0) return 28;
                if(got) break;
            }
        } else if(!room.Receive(message)) return 22;
        const auto now=Clock::now();
        if(fallback) {
            if(i==55) before=room.UdpFrames();
            if(i>=87 && i<130 && !room.Udp()) tcpWindow=true;
            if(i==130) after=room.UdpFrames();
        }
        if(i) {
            const auto ms=std::chrono::duration<double,std::milli>(now-previous).count();
            gaps.push_back(ms);
            if(ms>40) ++late;
        }
        previous=now;
        bytes+=message.size();
        if(!decoder.Decode(message)) return 25;
        if(!udp && !room.Send("i 0 0 0 -1 0 0 6.75 "+std::to_string(i+1))) return 23;
    }
    std::sort(gaps.begin(),gaps.end());
    const auto seconds=std::chrono::duration<double>(previous-joined).count();
    if(udp) {
        bytes=room.ReceivedBytes();
        std::printf("Actual UDP snapshots: %zu/251\n",room.UdpFrames());
        if(fallback) {
            if(!before || !tcpWindow || room.UdpFrames()<=after) return 29;
            std::puts("UDP -> TCP -> UDP on a single uninterrupted session passed.");
        }
    }
    std::printf("TLS+hello %.1f ms, RTT %d ms; %.1f Hz, %.1f KB/s, gaps: p50 %.1f, p95 %.1f, p99 %.1f, max %.1f ms, >40ms: %d/250\n",
        std::chrono::duration<double,std::milli>(joined-start).count(),room.Ping(),250/seconds,
        bytes/seconds/1000,gaps[125],gaps[237],gaps[247],gaps.back(),late);
    return 0;
}

// Drive the real pause menu, but only join the explicitly requested room.
static int BrowserCheck(std::string_view target)
{
    const auto endpoint=ServerAddress::Parse(target);
    if(!endpoint) return 60;
    App app;
    app.InitWorld();
    app.profile.name="Tee3D Test";
    app.r.width=1920;
    app.r.height=1080;
    app.SetPaused(true);
    auto click=[&](int x,int y) {
        app.inputFrame={};
        app.inputFrame.mousePressed[0]=true;
        app.inputFrame.cursorX=x;
        app.inputFrame.cursorY=y;
        app.UpdateInput(.01f);
        app.inputFrame={};
    };
    auto wait=[&](auto done) {
        for(int i=0;i<850;++i) {
            app.UpdateInput(.01f);
            if(done()) return true;
            Sleep(10);
        }
        return false;
    };
    click(1220,71);
    if(app.menu.page!=Menu::Browser) return 61;
    for(int query=0;query<2;++query) {
        if(query) click(1400,180);
        if(!wait([&]{return app.browser.State()!=ServerBrowser::Status::Loading;}) ||
           app.browser.State()!=ServerBrowser::Status::Ready) return 62;
    }
    const auto &rooms=app.browser.Rows();
    for(size_t i=0;i<rooms.size();++i) {
        const auto &room=rooms[i];
        if(room.address.Text()!=endpoint->Text()) continue;
        std::printf("Listing: %s %s %s %d/%d ping %d ms\n",room.name.c_str(),room.mode.c_str(),
                    room.map.c_str(),room.players,room.capacity,room.ping);
        if(room.players || room.ping<0) return 63;
        for(size_t page=0;page<i/7;++page) click(1090,585);
        click(1420,262+46*int(i%7));
        if(!wait([&]{return app.network.Connected() && app.network.Ack()!=0;})) return 64;
        if(app.network.Address()!=endpoint->Text() || app.network.RoomTitle()!=room.name ||
           ArenaName(app.arena.id)!=room.map) return 65;
        std::printf("Joined by menu. Authoritative snapshot acknowledged via %s.\n",app.network.Udp()?"UDP":"TCP");
        app.DisconnectRoom();
        return 0;
    }
    return 66;
}

// Use the same local-console dispatcher, engine stop/start, camera settings,
// room snapshots and Audio::Play as a player. No RCON or map changes.
static bool SetSoundView(App &app,float zoom,float fov)
{
    app.SetConsole(true);
    for(auto command:{"zoom "+std::to_string(zoom),"fov "+std::to_string(fov)}) {
        app.inputFrame.text=command;
        app.inputFrame.keysPressed[VK_RETURN]=true;
        app.UpdateInput(.01f);
    }
    app.SetConsole(false);
    return app.cameraDistance==zoom && app.r.fovDegrees==fov;
}

static bool CheckMix(const App &app,V3 offset,float gain,bool device)
{
    const auto trace=app.audio.ReadTrace();
    const auto expected=Spatialize({trace.cue,offset,gain},{},app.Right());
    const auto output=audio::Gains(expected.volume*app.volume,expected.pan);
    const auto close=[](float x,float y){ return std::abs(x-y)<.00001f; };
    const bool ok=trace.calls==1 && close(trace.mix.volume,expected.volume*app.volume) &&
        close(trace.mix.pan,expected.pan) && (!device || (trace.submitted && trace.consumed &&
        close(trace.output[0],output[0]) && close(trace.output[1],output[1])));
    if(!ok) std::fprintf(stderr,
        "%s zoom %.2f fov %.0f: calls=%u mix=(%.6f,%.6f) submitted=%d consumed=%d "
        "output=(%.6f,%.6f) expected=(%.6f,%.6f)\n",
        audio::Name(trace.cue),app.cameraDistance,app.r.fovDegrees,trace.calls,
        trace.mix.volume,trace.mix.pan,trace.submitted,trace.consumed,
        trace.output[0],trace.output[1],output[0],output[1]);
    return ok;
}

static int SoundCheck(App &a,App &b,const auto &spin)
{
    a.SetPaused(false);
    b.SetConsole(false);
    a.volume=b.volume=.02f; // Quiet test output; never change the Windows mixer.
    const auto folder=std::filesystem::path("resources")/"audio";
    if(!std::filesystem::exists(folder/"swing.wav") || !std::filesystem::exists(folder/"spawn.wav")) {
        std::fputs("Run --sound-check from a directory containing resources/audio.\n",stderr);
        return 80;
    }
    const bool outputA=a.audio.Init(folder),outputB=b.audio.Init(folder);
    std::printf("XAudio2 48 kHz stereo A=%d B=%d\n",outputA,outputB);
    auto ready=[](const App &app,bool device) {
        const auto trace=app.audio.ReadTrace();
        return trace.calls && (!device || trace.consumed);
    };
    const V3 farOffset{36,0,0};
    enum Mode { Peer, Free, Follow, Offline };
    for(auto mode:{Peer,Free,Follow,Offline}) {
        if(mode==Free) {
            b.SetSpectator(true);
            if(!spin([&]{return b.spectator;})) return 81;
            b.spectatorEye=a.player+App::BodyOffset-farOffset;
        } else if(mode==Follow) {
            const auto it=std::find_if(b.bots.begin(),b.bots.end(),[&](const Bot &bot){
                return bot.peerId==a.network.Id() && bot.alive;
            });
            if(it==b.bots.end()) return 82;
            b.following=int(it-b.bots.begin()); // Keep the free eye far away.
        } else if(mode==Offline) {
            a.DisconnectRoom();
            b.DisconnectRoom();
            a.InitWorld();
            b.InitWorld();
            b.bots.resize(1);
            b.bots.front().spawn=b.player+farOffset;
        }
        for(float zoom:{4.65f,6.75f,11.f}) for(float fov:{45.f,56.f,105.f}) {
            if(!SetSoundView(a,zoom,fov) || !SetSoundView(b,zoom,fov)) return 83;
            if(!spin([&]{return a.fireCooldown==0;})) return 84;
            if(mode==Offline) b.bots.front().alive=false;
            a.audio.TraceCue(Cue::Swing);
            b.audio.TraceCue(mode==Offline ? Cue::Spawn : Cue::Swing);
            a.inputFrame.mousePressed[0]=true;
            a.UpdateInput(.01f);
            a.inputFrame={};
            const bool received=spin([&]{return ready(a,outputA) && ready(b,outputB);},180);
            if(mode!=Offline && (!a.network.Connected() || !b.network.Connected())) return 85;
            const V3 offset=mode==Peer ? a.player-b.player : mode==Follow ? V3{} : farOffset;
            std::printf("%s zoom %.2f fov %.0f: A %.6f B %.6f distance %.2f\n",
                mode==Peer ? "peer" : mode==Free ? "free" : mode==Follow ? "follow" : "local",
                zoom,fov,a.audio.ReadTrace().mix.volume,b.audio.ReadTrace().mix.volume,Len(offset));
            if(!CheckMix(a,{},.79f,outputA) ||
               !CheckMix(b,offset,mode==Offline ? .75f : .79f,outputB) || !received) return 86;
        }
    }
    std::puts("Local and network sound mix passed: 4 views x 9 settings x 2 clients.");
    if(!outputA || !outputB) {
        std::fputs("Incomplete: XAudio2 device not available for both clients.\n",stderr);
        return 87;
    }
    std::puts("XAudio2 consumed source buffers with expected stereo gains (not a speaker recording).");
    return 0;
}

// The two clients share a process, so switch the UI locale at their poll
// boundaries. Transport workers must leave formatting to the receiving UI.
static int LanguageCheck(App &a,App &b,auto &spin)
{
    a.SetPaused(false);
    b.SetConsole(false);
    const auto id=a.network.Id(), peer=b.network.Id();
    const auto seat=" #"+std::to_string(id);
    const auto other=" #"+std::to_string(peer);
    auto notices=[&](std::string zh,std::string en) {
        if(spin([&]{return a.chat.LastSystem()==zh && b.chat.LastSystem()==en;})) return true;
        std::fprintf(stderr,"Notices: %s / %s\n",std::string(a.chat.LastSystem()).c_str(),
                     std::string(b.chat.LastSystem()).c_str());
        return false;
    };
    if(!notices("「测试 B」"+other+" 加入了游戏","测试 B"+other+" joined the game.")) return 110;
    a.profile.name="本地游戏";
    a.SendName();
    if(!notices("「测试 A」"+seat+" 改名为「本地游戏」","测试 A"+seat+" changed their name to 本地游戏.")) return 111;
    if(!spin([&]{return b.PeerName(id)=="本地游戏";})) return 112;
    constexpr std::string_view message="服务器列表 {0} / 本地游戏";
    a.network.Command("chat "+playertext::Encode(message));
    float opacity;
    if(!spin([&]{return a.chat.Recent(id,opacity)==message && b.chat.Recent(id,opacity)==message;})) return 113;
    a.SetSpectator(true);
    if(!notices("「本地游戏」"+seat+" 加入了旁观队伍","本地游戏"+seat+" joined the spectators.")) return 114;
    const auto next=a.arena.id==ArenaId::DM1 ? ArenaId::Baseplate : ArenaId::DM1;
    const std::string map=ArenaName(next);
    a.StartVote(Proposal::Map,int(next));
    if(!notices("「本地游戏」"+seat+" 发起投票 · 更换地图："+map,
                "本地游戏"+seat+" called a vote: Change map: "+map)) return 115;
    b.CastVote(false);
    if(!notices("投票未通过 · 更换地图："+map+"（0 赞成，1 反对）",
                "Vote failed: Change map: "+map+" (0 yes, 1 no)")) return 116;
    std::puts("Chinese + English join, rename, raw chat, spectators and vote notices passed.");
    return 0;
}

int main(int argc,char**argv)
{
    if(argc==3 && std::string_view(argv[1])=="--browser-check") return BrowserCheck(argv[2]);
    if(argc==2 && std::string_view(argv[1])=="--timing") return MeasureStream(true);
    if(argc==2 && std::string_view(argv[1])=="--timing-udp") return MeasureStream(true,true);
    if(argc==2 && std::string_view(argv[1])=="--fallback") return MeasureStream(true,true,true);
    if(argc==2 && std::string_view(argv[1])=="--timing-full") return MeasureStream(false);
    const bool full=argc==2 && std::string_view(argv[1])=="--private-check";
    const bool consoleCheck=argc==2 && std::string_view(argv[1])=="--console-check";
    const bool creditsCheck=argc==2 && std::string_view(argv[1])=="--credits-check";
    const bool launchCheck=argc==2 && std::string_view(argv[1])=="--launch-check";
    const bool mismatch=argc==2 && std::string_view(argv[1])=="--map-mismatch-check";
    const bool mapCheck=mismatch || (argc==2 && std::string_view(argv[1])=="--map-check");
    const bool soundCheck=argc>1 && std::string_view(argv[1])=="--sound-check";
    if(soundCheck && argc!=2) return 80;
    const bool languageCheck=argc==2 && std::string_view(argv[1])=="--language-check";
    if(languageCheck && !i18n::Load("resources/languages/en.txt")) return 109;
    const bool addressCheck=consoleCheck || creditsCheck || soundCheck || launchCheck || mapCheck || languageCheck ||
        (argc>1 && std::string_view(argv[1])=="--address-check");
    if(addressCheck) {
        // Use the local fixture's settings, never the player's server.txt.
        const auto root=std::filesystem::temp_directory_path()/L"Tee3D-loopback-test";
        if(!std::filesystem::exists(root/L"Tee3D/trusted/127.0.0.1_21452.sha256") ||
           !SetEnvironmentVariableW(L"LOCALAPPDATA",root.c_str())) return 55;
    }
    // Never send the administrator test command to a custom room.
    if(full && ServerAddress::Load().TrustedPin()!=CertificatePin) return 49;
    App a,b;
    a.InitWorld();
    b.InitWorld();
    a.profile.name="测试 A";
    b.profile.name="测试 B";
    if(addressCheck) {
        // A local test fixture with its own saved pin. Enter the address
        // through the same menu the player uses, without touching a public room.
        a.r.width=1920;
        a.r.height=1080;
        if(launchCheck) {
            a.start.Open(a);
            a.inputFrame.mousePressed[0]=true;
            a.inputFrame.cursorX=455;
            a.inputFrame.cursorY=609;
            a.UpdateInput(.01f);
            if(a.start.AtHome() || !a.start.Active() || a.menu.page!=Menu::Game) return 90;
            a.inputFrame={};
        }
        a.SetPaused(true);
        a.inputFrame.mousePressed[0]=true;
        a.inputFrame.cursorX=850;
        a.inputFrame.cursorY=270;
        a.UpdateInput(.01f);
        if(!a.menu.address.focused) return 50;
        a.inputFrame={};
        a.inputFrame.text="127.0.0.1:21452";
        a.inputFrame.keysPressed[VK_RETURN]=true;
        a.UpdateInput(.01f);
        a.inputFrame={};
        if(!a.network.Connecting()) return 51;
        if(creditsCheck) {
            a.SetPaused(true);
            a.menu.page=Menu::About;
            a.EnterCredits();
            if(!a.network.Connecting() || a.menu.page!=Menu::ConfirmCredits || a.credits) return 70;
        }
    } else a.ConnectRoom();
    auto spin=[&](auto condition,int n=550){
        for(int i=0;i<n;++i) {
            a.UpdateInput(.01f);
            if(languageCheck) i18n::English(true);
            b.UpdateInput(.01f);
            if(languageCheck) i18n::English(false);
            if(condition()) return true;
            Sleep(10);
        }
        std::fprintf(stderr,"Client A: %s id %d; B: %s id %d\n",std::string(a.network.Status()).c_str(),a.network.Id(),
                     std::string(b.network.Status()).c_str(),b.network.Id());
        return false;
    };
    if(!spin([&]{return a.network.Connected();},1200)) return 1;
    if(launchCheck) {
        if(a.start.Active() || a.paused) return 91;
        a.DisconnectRoom();
        a.UpdateInput(.01f);
        if(!a.start.AtHome() || !a.paused) return 92;
        std::puts("Launch, direct connection and disconnect to home passed.");
        return 0;
    }
    if(creditsCheck) {
        auto click=[&](int x,int y) {
            a.inputFrame={};
            a.inputFrame.cursorX=x;
            a.inputFrame.cursorY=y;
            a.inputFrame.mousePressed[0]=true;
            a.UpdateInput(.01f);
        };
        if(a.menu.page!=Menu::ConfirmCredits || a.credits) return 71;
        a.inputFrame.keysPressed[VK_ESCAPE]=true;
        a.UpdateInput(.01f);
        if(a.menu.page!=Menu::About || !a.network.Connected()) return 72;
        click(1300,476);
        click(760,360);
        if(a.menu.page!=Menu::About || a.credits || !a.network.Connected()) return 73;
        click(1300,476);
        if(a.menu.page!=Menu::ConfirmCredits || a.credits || !a.network.Connected()) return 74;
        click(1130,360);
        if(!a.credits || a.network.Connecting() || a.network.Connected() || a.offline) return 75;
        std::puts("Credits: pending join, Esc, cancel, confirmed disconnect passed.");
        return 0;
    }
    if(addressCheck) {
        if(a.network.Address()!="127.0.0.1:21452" || ServerAddress::Load().Text()!=a.network.Address() ||
           a.network.Status().find("127.0.0.1")!=std::string_view::npos) return 52;
        b.SetConsole(true);
        b.inputFrame.text="connect 127.0.0.1:21452";
        b.inputFrame.keysPressed[VK_RETURN]=true;
        b.UpdateInput(.01f);
        b.inputFrame={};
        if(!spin([&]{return b.network.Connected() && a.network.Ack() && b.network.Ack();},1200)) return 53;
        if(b.network.RoomTitle()!=a.network.RoomTitle() || b.network.RoomTitle().empty()) return 54;
        std::printf("Menu + F1, custom port, snapshots and saved address passed (%s / %s).\n",
                    a.network.Udp()?"UDP":"TCP",b.network.Udp()?"UDP":"TCP");
        if(soundCheck) return SoundCheck(a,b,spin);
        if(languageCheck) return LanguageCheck(a,b,spin);
        if(mapCheck) {
            // Only run in the isolated room, with tests/fixtures/maps/courtyard.map
            // installed beside both executables. Exercise a non-contiguous map ID.
            a.SetPaused(false);
            b.SetConsole(false);
            const auto *map=ArenaMaps().Find("Courtyard");
            if(!map || int(map->id)!=42 || !map->bots.empty()) return 93;
            a.StartVote(Proposal::Map,42);
            if(!spin([&]{return a.vote.active && b.vote.active &&
                a.vote.target==42 && b.vote.target==42;})) return 94;
            a.CastVote(true);
            b.CastVote(true);
            if(mismatch) {
                // The fixture has valid files on both sides, but the server
                // has a different layout under the very same name and ID.
                auto rejected=[](const App &app) {
                    return !app.network.Connected() && !app.network.Connecting() && !app.offline &&
                           app.arena.id==ArenaId::Baseplate && !app.vote.active &&
                           app.network.Status().find("地图校验不一致：Courtyard")!=std::string_view::npos;
                };
                if(!spin([&]{return rejected(a) && rejected(b);})) return 97;
                std::puts("Both clients rejected the changed map and restored local play.");
                return 0;
            }
            if(!spin([&]{return a.arena.id==map->id && b.arena.id==map->id &&
                !a.vote.active && !b.vote.active;})) return 95;
            if(a.bots.size()!=8 || b.bots.size()!=8 || a.pickups.size()!=4 || b.pickups.size()!=4 ||
               Len(a.player-map->arena.spawn)>.01f || Len(b.player-map->arena.landings[0])>.01f ||
               !a.arena.Grounded(a.player) || !b.arena.Grounded(b.player)) return 96;
            std::puts("Two clients: voted into Courtyard #42, spawns, collision, pickups and roster passed.");
            return 0;
        }
        if(consoleCheck) {
            auto submit=[&](std::string text) {
                b.inputFrame={};
                b.inputFrame.text=std::move(text);
                b.inputFrame.keysPressed[VK_RETURN]=true;
                b.UpdateInput(.01f);
                b.inputFrame={};
            };
            // Only the disposable loopback server uses this fixture value.
            b.inputFrame.keysPressed[VK_F2]=true;
            b.UpdateInput(.01f);
            if(!b.console.remoteActive || !b.console.remote.Locked()) return 70;
            submit("unit-test");
            if(!spin([&]{return b.console.remote.mode==Console::Mode::Admin;})) return 71;
            submit("give all");
            if(!spin([&]{return b.armor==10 && b.Owns(Grenade);})) return 72;
            if(!a.console.remote.Locked()) return 73;
            submit("give ninja");
            if(!spin([&]{return b.weapon==Ninja && b.ninja.remaining>0;})) return 100;
            b.SetConsole(false);
            b.SetPaused(false);
            const auto before=b.player;
            b.pitch=PI/2;
            b.inputFrame.mousePressed[0]=true;
            b.UpdateInput(.01f);
            b.inputFrame={};
            if(!spin([&] {
                for(const auto &peer:a.bots)
                    if(peer.peerId==b.network.Id() && peer.weapon==Ninja && peer.attackAge<.5f &&
                       peer.pos.y>before.y+1 && b.player.y>before.y+1) return true;
                return false;
            })) return 101;
            std::puts("Ninja: local dash and authoritative peer movement passed.");
            b.inputFrame.keysPressed[VK_F2]=true;
            b.UpdateInput(.01f);
            b.inputFrame={};
            submit("rcon_logout");
            if(!spin([&]{return b.console.remote.mode==Console::Mode::Password;})) return 74;
            const float start=b.time;
            if(!spin([&]{return b.time>start+2.1f;})) return 75;
            submit("unit-test");
            if(!spin([&]{return b.console.remote.mode==Console::Mode::Admin;})) return 76;
            b.DisconnectRoom();
            if(b.console.remote.mode!=Console::Mode::Password || b.localAdmin) return 77;
            std::puts("F2 authentication, private grant, logout, re-login and disconnect passed.");
        }
        a.DisconnectRoom();
        b.DisconnectRoom();
        return 0;
    }
    b.ConnectRoom();
    if(!spin([&]{return b.network.Connected() && a.bots.at(3+b.network.Id()).alive;},1200)) return 2;
    const int id=a.network.Id(),peer=b.network.Id();
    if(!spin([&]{return a.network.Ack() && b.network.Ack() &&
        a.PeerName(peer)==b.profile.name && b.PeerName(id)==a.profile.name;})) return 18;
    if(argc==2 && std::string_view(argv[1])=="--spectator-check") {
        // Same 1920x1080 Esc menu hit boxes as PauseTests. No privileged
        // commands and no changes to the map or other players.
        a.r.width=1920;
        a.r.height=1080;
        auto click=[&](int x) {
            a.SetPaused(true);
            a.inputFrame={};
            a.inputFrame.mousePressed[0]=true;
            a.inputFrame.cursorX=x;
            a.inputFrame.cursorY=169;
            a.UpdateInput(.01f);
            a.inputFrame={};
        };
        const auto label="「测试 A」 #"+std::to_string(id);
        click(501);
        if(!spin([&]{
            return !a.paused && a.spectator && b.bots.at(3+id).spectator &&
                   a.chat.LastSystem()==label+" 加入了旁观队伍" && b.chat.LastSystem()==a.chat.LastSystem();
        })) return 44;
        const auto start=a.time;
        if(!spin([&]{return a.time>start+.6f;})) return 45;
        click(682);
        if(!spin([&]{
            return !a.paused && !a.spectator && !b.bots.at(3+id).spectator &&
                   a.chat.LastSystem()==label+" 重新加入了游戏" && b.chat.LastSystem()==a.chat.LastSystem();
        })) return 46;
        // Only propose in an otherwise empty room and reject the change.
        bool privateRoom=true;
        for(const auto &bot:a.bots)
            if(bot.peerId && bot.peerId!=peer && !bot.kicked) privateRoom=false;
        if(privateRoom) {
            const auto initial=a.arena.id;
            a.StartVote(Proposal::Map,initial==ArenaId::DM1 ? 0 : 1);
            if(!spin([&]{return a.vote.active && b.vote.active &&
                a.chat.LastSystem().starts_with(label+" 发起投票") && b.chat.LastSystem()==a.chat.LastSystem();})) return 47;
            b.CastVote(false);
            if(!spin([&]{return !a.vote.active && !b.vote.active && a.arena.id==initial &&
                b.chat.LastSystem().starts_with("投票未通过") && b.chat.LastSystem()==a.chat.LastSystem();})) return 48;
            std::puts("Both clients received vote start and result. Map unchanged.");
        }
        a.DisconnectRoom();
        b.DisconnectRoom();
        Sleep(160);
        std::puts("Two-client Esc menu spectator and rejoin announcements passed.");
        return 0;
    }
    if(a.Owns(Grenade) || b.Owns(Rifle)) return 19;
    std::puts("Names, prediction acknowledgements and spawn inventory passed.");
    for(int n=0;n<150 && (!a.network.Udp() || !b.network.Udp());++n) {
        a.UpdateInput(.01f);
        b.UpdateInput(.01f);
        Sleep(10);
    }
    std::printf("Live transport: A %s, B %s\n",a.network.Udp()?"UDP":"TCP",b.network.Udp()?"UDP":"TCP");
    int occupied=1;
    for(const auto &bot:a.bots) if(bot.peerId && !bot.kicked) ++occupied;
    std::printf("Room #%d + #%d, total %d; map %s; RTT %d ms\n",id,peer,occupied,ArenaName(a.arena.id),a.network.Ping());
    const auto start=a.player;
    a.inputFrame.keysDown['D']=true;
    a.UpdateInput(.01f);
    if(Len(a.player-start)<.00001f) return 20;
    if(!spin([&]{return Len(b.bots.at(3+id).pos-start)>.7f && Len(a.player-start)>.7f;})) return 3;
    a.inputFrame={};
    if(full && occupied==2) {
        if(a.chat.LastSystem().find("测试 B")==std::string::npos) return 31;
        auto jump=[&] {
            b.inputFrame.keysPressed[VK_SPACE]=true;
            b.UpdateInput(.01f);
            b.inputFrame={};
        };
        jump();
        if(!spin([&]{return !b.grounded && a.bots.at(3+peer).velocity.y>0;})) return 32;
        jump();
        if(!spin([&]{return !a.bots.at(3+peer).doubleJump;})) return 33;
        if(!spin([&]{return a.bots.at(3+peer).doubleJump && b.grounded;})) return 34;
        std::puts("System join and remote double jump passed.");
        {
            Transport observer;
            std::string line;
            if(!observer.Connect(ServerAddress::Load()) || !observer.Receive(line)) return 14;
            a.inputFrame.keysPressed['T']=true;
            a.UpdateInput(.01f);
            if(!spin([&]{return b.bots.at(3+id).typing;})) return 35;
            a.inputFrame.text="你好";
            a.inputFrame.keysPressed[VK_RETURN]=true;
            a.UpdateInput(.01f);
            bool received=false;
            for(int n=0;n<100 && observer.Receive(line);++n) {
                a.UpdateInput(.01f);
                b.UpdateInput(.01f);
                if(line.substr(0,line.find('\n')).find("chat "+std::to_string(id)+" e4bda0e5a5bd")!=line.npos) {
                    received=true;
                    break;
                }
            }
            if(!received) return 15;
            float opacity;
            if(!spin([&]{return !b.bots.at(3+id).typing && b.chat.Recent(id,opacity)=="你好";})) return 36;
            std::puts("T key and Chinese chat broadcast passed.");
        }
        // Explicit, opt-in test only on the owner's empty room.
        a.AdminCommand("give","all");
        const float t=a.time;
        if(!spin([&]{return a.time>t+.27f;}) || a.armor==10) return 4;
        wchar_t base[MAX_PATH]{};
        GetEnvironmentVariableW(L"LOCALAPPDATA",base,MAX_PATH);
        std::ifstream input(std::filesystem::path(base)/L"Tee3D/Admin/RCON.txt");
        std::string auth,password;
        if(!(input>>auth>>password)) return 5;
        a.SetConsole(true,true);
        a.inputFrame.text=password;
        a.inputFrame.keysPressed[VK_RETURN]=true;
        a.UpdateInput(.01f);
        if(!spin([&]{return a.console.remote.mode==Console::Mode::Admin;})) return 44;
        a.inputFrame.text="give all";
        a.inputFrame.keysPressed[VK_RETURN]=true;
        a.UpdateInput(.01f);
        a.SetConsole(false);
        if(!spin([&]{return a.armor==10 && a.Owns(Grenade);} )) return 6;
        a.AdminCommand("mute_chat",std::to_string(peer)+" 5");
        if(!spin([&]{return b.chat.LastSystem().ends_with("被禁言 5 秒");})) return 37;
        b.network.Command("chat 41");
        if(!spin([&]{return b.chat.LastSystem().starts_with("你已被禁言");})) return 38;
        a.AdminCommand("unmute_chat",std::to_string(peer));
        if(!spin([&]{return b.chat.LastSystem().ends_with("已解除禁言");})) return 39;
        a.AdminCommand("tune","gravity 0.4");
        if(!spin([&]{return a.rules.gravity==.4f && b.rules.gravity==.4f;})) return 40;
        a.AdminCommand("tune_reset",{});
        if(!spin([&]{return b.rules==tuning::Rules{};})) return 41;
        std::puts("Typing, chat bubbles, mute and shared tuning passed.");
        a.StartVote(Proposal::Map,0);
        if(!spin([&]{return a.vote.active && b.vote.active && a.vote.total==2;})) return 7;
        b.CastVote(true);
        if(!spin([&]{return a.vote.yes==1 && b.vote.choice==1;})) return 8;
        a.AdminCommand("force_vote","yes");
        if(!spin([&]{return a.arena.id==ArenaId::Baseplate && b.arena.id==ArenaId::Baseplate;})) return 9;
        b.SetSpectator(true);
        if(!spin([&]{return b.spectator && a.bots.at(3+peer).spectator;})) return 10;
        b.inputFrame.keysDown[VK_CONTROL]=true;
        if(!spin([&]{return b.camEye.y<-4;})) return 42;
        b.inputFrame={};
        for(int n=0;n<5;++n) {
            b.inputFrame.keysPressed[VK_RIGHT]=true;
            b.UpdateInput(.01f);
            b.inputFrame={};
            if(b.following==3+id) break;
        }
        if(b.following!=3+id) return 16;
        b.inputFrame.keysPressed[VK_F5]=true;
        b.UpdateInput(.01f);
        b.inputFrame={};
        if(Len(b.camEye-b.bots[b.following].pos)>1.3f) return 17;
        std::puts("Spectator first-person follow passed.");
        a.AdminCommand("kick",std::to_string(peer));
        if(!spin([&]{return !b.network.Connected() && a.bots.at(3+peer).kicked;})) return 11;
        if(!a.chat.LastSystem().ends_with("被踢出了房间") || b.chat.LastSystem()!="你已被踢出房间")
            return 43;
        a.AdminCommand("map","dm1");
        if(!spin([&]{return a.arena.id==ArenaId::DM1;})) return 12;
        std::puts("Live admin boundary, vote, change map, spectate, kick passed.");
    }
    a.DisconnectRoom();
    b.DisconnectRoom();
    if(a.arena.id!=ArenaId::Baseplate || a.localAdmin || a.bots.size()!=4) return 13;
    Sleep(160);
    std::puts("Real network movement and offline restore passed.");
}
