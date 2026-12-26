#include "Game.h"
#include <chrono>
#include <csignal>
#include <cstdio>
#include <thread>

void tee::App::DrawScene(bool) {}

#define CHECK(x) do { if(!(x)) { std::fprintf(stderr,"first join line %d: %s\n",__LINE__,#x); return 1; } } while(false)

int main(int argc,char **argv)
{
#ifndef _WIN32
    std::signal(SIGPIPE,SIG_IGN);
#endif
    using namespace std::chrono_literals;
    CHECK(argc==2 || (argc==3 && std::string_view(argv[2])=="--changed"));
    tee::App app;
    app.InitWorld();
    app.profile.name="FirstJoin";
    app.r.width=1190;
    app.r.height=1080;
    app.start.Open(app);
    const auto endpoint=tee::ServerAddress::Parse("127.0.0.1:21452").value();
    auto wait=[&](auto done) {
        const auto deadline=std::chrono::steady_clock::now()+8s;
        while(!done() && std::chrono::steady_clock::now()<deadline) {
            app.inputFrame={};
            app.UpdateInput(.01f);
            std::this_thread::sleep_for(10ms);
        }
        return done();
    };
    auto prompt=[&] { return !app.network.PendingPin().empty(); };
    auto joined=[&] { return app.network.Connected() && app.network.Udp(); };
    if(argc==3) {
        CHECK(endpoint.TrustedPin()==argv[1] && app.ConnectRoom(endpoint.Text()));
        CHECK(wait([&] { return prompt() || !app.network.Connecting(); }));
        CHECK(!prompt() && !app.network.Connected() && endpoint.TrustedPin()==argv[1]);
        std::puts("Changed certificate rejected without replacing the stored pin");
        return 0;
    }
    CHECK(endpoint.CanRememberPin());
    CHECK(app.ConnectRoom(endpoint.Text()) && wait(prompt));
    CHECK(app.network.PendingPin()==argv[1] && !app.network.Connected());
    app.inputFrame.keysPressed[VK_RETURN]=true;
    app.UpdateInput(.01f);
    CHECK(prompt() && endpoint.CanRememberPin());
    app.inputFrame={};
    app.inputFrame.keysPressed[VK_ESCAPE]=true;
    app.UpdateInput(.01f);
    CHECK(!prompt() && !app.network.Connecting() && endpoint.CanRememberPin());
    CHECK(app.ConnectRoom(endpoint.Text()) && wait(prompt));
    CHECK(app.network.PendingPin()==argv[1]);
    app.inputFrame={};
    app.inputFrame.mousePressed[0]=true;
    app.inputFrame.cursorX=730;
    app.inputFrame.cursorY=430;
    app.UpdateInput(.01f);
    CHECK(endpoint.TrustedPin()==argv[1] && !prompt());
    CHECK(wait(joined) && !app.paused);
    app.DisconnectRoom();
    CHECK(app.ConnectRoom(endpoint.Text()) && wait(joined) && !prompt());
    app.DisconnectRoom();
    std::puts("First join: cancel, confirm fingerprint, UDP and trusted reconnect passed");
}
