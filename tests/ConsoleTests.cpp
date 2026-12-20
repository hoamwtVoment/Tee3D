#include "Game.h"

#include <cstdio>
#include <cstdlib>

// Exercise the normal input dispatcher without taking focus or opening a window.
void tee::App::DrawScene(bool) {}

namespace tee {
struct ConsoleTest {
    static std::string Display(const Console &console) { return console.DisplayLine(); }
    static bool Logged(const Console &console,std::string_view value) {
        for(const auto &entry:console.log)
            if(entry.text.find(value)!=std::string::npos) return true;
        return false;
    }
    static bool Stored(const Console &console,std::string_view value) {
        for(const auto &command:console.history)
            if(command.find(value)!=std::string::npos) return true;
        return console.draft.find(value)!=std::string::npos || console.prefix.find(value)!=std::string::npos;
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
    CHECK(app.rules.gravity==.5f && ConsoleTest::Logged(app.console,"Admin only"));
    app.localAdmin=true;
    Run(app,"tune gravity 0.25");
    Run(app,"tune gravity nan");
    CHECK(app.rules.gravity==.25f);
    Run(app,"tune gravity");
    CHECK(ConsoleTest::Logged(app.console,"gravity = 0.25"));
    Run(app,"tune_dump");
    CHECK(ConsoleTest::Logged(app.console,"hook_length = 380"));
    Run(app,"tune_reset");
    CHECK(app.rules==tuning::Rules{});
    app.localAdmin=false;
    Run(app,"mute_chat 2 30");
    CHECK(ConsoleTest::Logged(app.console,"Join a room first.") && app.muted);
    Run(app,"mute_chat 1 3601");
    Run(app,"unmute_chat 2 5");
    CHECK(ConsoleTest::Logged(app.console,"Usage: mute_chat") && ConsoleTest::Logged(app.console,"Usage: unmute_chat"));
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

    app.StartVote(Proposal::Map,int(ArenaId::DM1));
    CHECK(app.vote.active);
    Run(app,"force_vote yes");
    Run(app,"force_vote no");
    Run(app,"map dm1");
    Run(app,"kick 101");
    Run(app,"give all");
    CHECK(app.vote.active && app.arena.id==ArenaId::Baseplate);
    CHECK(!app.bots.front().kicked && app.bots.front().alive && app.armor==0);
    Run(app,"rcon_logout");
    for(auto command:{"kick 0","kick 9","kick 105","kick 1; reset","force_vote true",
                      "map invalid","reset extra","give all now","rcon_auth","rcon_logout now"}) {
        Run(app,"clear");
        Run(app,command);
        CHECK(ConsoleTest::Logged(app.console,"Usage: "));
    }
    app.bots[0].kicked=true;
    app.bots[1].peerId=7;
    Run(app,"clear");
    Run(app,"status");
    CHECK(ConsoleTest::Logged(app.console,"Player #7"));
    CHECK(!ConsoleTest::Logged(app.console,"Bot #101"));
    CHECK(ConsoleTest::Logged(app.console,"Bot #103"));
}

void IndependentShrine()
{
    App app;
    app.InitWorld();
    Send(app,{},VK_F1);
    Run(app,"give shrine");
    CHECK(!app.hasShrine && ConsoleTest::Logged(app.console,"Admin only."));
    app.localAdmin=true;
    Run(app,"give all");
    CHECK(!app.hasShrine);
    Run(app,"weapon 5");
    const auto ammo=app.ammo;
    Run(app,"give shrine");
    CHECK(app.hasShrine && app.weapon==Rifle && app.ammo==ammo);
    Send(app,{},VK_F1);
    Send(app,{},'6');
    CHECK(app.hasShrine && app.weapon==Rifle);
    app.inputFrame={};
    app.inputFrame.wheel=WHEEL_DELTA;
    app.UpdateInput(.02f);
    CHECK(app.weapon==Hammer && app.hasShrine);
    Send(app,{},'R');
    CHECK(!app.hasShrine && app.shrine.Active() && !app.skipShrineCamera);
    CHECK(app.weapon==Hammer && app.ammo==ammo);
    app.inputFrame={};
    app.inputFrame.keysDown['W']=true;
    app.UpdateInput(.02f);
    CHECK(app.shrine.age>0 && app.skipShrineCamera);
    Send(app,{},'R');
    CHECK(!app.shrine.Active() && !app.hasShrine);
    CHECK(app.shrineOutros[0].cast.Active() && !app.shrineOutros[0].cutIn);
    CHECK(app.GrantShrine());
    Send(app,{},'R');
    CHECK(app.shrine.Active() && !app.skipShrineCamera && !app.shrineOutros[0].cast.Active());
    app.ChangeMap(ArenaId::DM1);
    CHECK(!app.hasShrine && !app.shrine.Active() && !app.shrineOutros[0].cast.Active());
}

void ShrineCancellation()
{
    for(int ticks:{25,75,265,510}) {
        App app;
        app.InitWorld();
        CHECK(app.GrantShrine());
        Send(app,{},'R');
        for(int i=0;i<ticks;++i) Send(app);
        const float age=app.shrine.age;
        const auto &out=app.shrineOutros[0];
        CHECK(app.arena.shrines.empty()==(age<Shrine::Emerge));
        const int kills=app.kills;
        Send(app,{},'R');
        CHECK(!app.shrine.Active() && !app.hasShrine && app.arena.shrines.empty());
        CHECK(out.cast.age==age && out.cutIn==(ticks<510) && out.Progress()==0);
        CHECK(app.ShrineMusic().age==age);
        float gain=app.ShrineMusic().gain;
        CHECK(gain>0);
        for(int i=0;i<48;++i) {
            Send(app);
            const auto mix=app.ShrineMusic();
            CHECK(mix.gain<=gain && (age>=Shrine::Open || mix.age<Shrine::Open));
            if(i==1) CHECK(mix.gain>0 && mix.gain<gain && mix.age>age);
            if(i==21) CHECK(out.Strength()>.48f && out.Strength()<.54f);
            CHECK(app.arena.shrines.empty() && app.kills==kills);
            gain=mix.gain;
        }
        CHECK(!out.cast.Active() && gain==0 && app.ShrineMusic().age<0);
    }
}

} // namespace

int main()
{
    Editing();
    Commands();
    ConnectionInput();
    Administration();
    IndependentShrine();
    ShrineCancellation();
    std::puts("Console checks passed");
}
