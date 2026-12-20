#include "ServerBrowser.h"
#include <chrono>
#include <cstdio>
#include <thread>

// The integration fixture supplies its own loopback master and game server.
int main(int argc,char **argv)
{
    if(argc!=2) return 1;
    tee::ServerBrowser browser;
    browser.Refresh(std::string("127.0.0.1:")+argv[1]);
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(6);
    while(browser.State()==tee::ServerBrowser::Status::Loading) {
        if(std::chrono::steady_clock::now()>=deadline) return 2;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        browser.Poll();
    }
    if(browser.State()!=tee::ServerBrowser::Status::Ready) return 3;
    for(const auto &room:browser.Rows()) {
        std::printf("%s %d %d %s %s %d\n",room.address.Text().c_str(),room.players,room.capacity,
                    room.mode.c_str(),room.map.c_str(),room.ping);
    }
}
