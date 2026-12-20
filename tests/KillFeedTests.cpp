#include "KillFeed.h"
#include "PlayerText.h"
#include "../server/Controller.h"

#include <cstdio>
#include <cstdlib>
#include <sstream>

using namespace tee;

namespace {
void Check(bool value,const char *what)
{
    if(value) return;
    std::fprintf(stderr,"killfeed: %s\n",what);
    std::exit(1);
}
}

int main()
{
    KillFeed feed;
    const auto alice=playertext::Encode("Alice");
    const auto bob=playertext::Encode("Bob");
    const std::string line="frag 7 1 2 1 "+alice+" "+bob;
    Check(feed.Receive(line),"accepted valid event");
    Check(feed.Entries().size()==1,"one entry");
    Check(feed.Entries().front().killer=="Alice" &&
          feed.Entries().front().victim=="Bob" &&
          feed.Entries().front().cause==Gun,"names and weapon");
    Check(!feed.Receive(line),"duplicate serial ignored");
    Check(!feed.Receive("frag 6 1 2 1 "+alice+" "+bob),"old serial ignored");
    Check(!feed.Receive("frag 8 1 2 99 "+alice+" "+bob),"invalid weapon ignored");

    Check(feed.Receive("frag 8 2 2 0 "+bob+" "+bob),"suicide accepted");
    Check(feed.Entries().back().suicide,"suicide marker");
    Check(feed.Receive("frag 9 0 2 -1 - "+bob),"environment event accepted");
    Check(feed.Entries().back().killer=="环境" &&
          feed.Entries().back().victim=="Bob","environment labels");

    Check(feed.Entries().front().Opacity()==1.f,"new entry fully visible");
    feed.Advance(KillFeed::Lifetime-.375f);
    Check(feed.Entries().front().Opacity()==.5f,"halfway through final 750 ms fade");
    feed.Advance(.365f);
    Check(feed.Entries().size()==3,"events remain before expiry");
    feed.Advance(.02f);
    Check(feed.Entries().empty(),"expired events removed");

    Death local{Death::Self,Rifle};
    feed.Local(local,"Fixture");
    Check(feed.Entries().back().killer=="Fixture" &&
          feed.Entries().back().victim=="你","local self event");

    // The stats panel in HUD.cpp starts at 12 and is 89 logical pixels tall.
    Check(KillFeed::Top(false)==12.f && KillFeed::Top(true)>12.f+89.f,
          "notifications clear the stats panel only when enabled");
    for(size_t i=1;i<=KillFeed::Limit;++i)
        feed.Local(local,"Player "+std::to_string(i));
    Check(feed.Entries().size()==KillFeed::Limit &&
          feed.Entries().front().killer=="Player 1" &&
          feed.Entries().back().killer=="Player "+std::to_string(KillFeed::Limit),
          "burst evicts oldest entry and keeps arrival order");

    // A map change clears the display, not the connection's sequence number.
    feed.Clear();
    Check(feed.Entries().empty() && !feed.Receive(line),"no replay after map change");
    Check(feed.Receive("frag 10 1 2 1 "+alice+" "+bob),"next serial after map change");
    feed={};
    Check(feed.Receive(line),"new connection starts its own sequence");

    // Exercise the authoritative opt-in and reliable notice path as well as
    // the parser above. Player 1 starts facing player 2 on DM1's test spawn.
    Controller room([](std::string_view) { return false; });
    Check(room.Join()==1 && room.Join()==2,"controller joins");
    room.Command(1,"i kill1");
    room.Command(2,"i kill1");
    bool requested=false;
    room.Frame(1,&requested);
    room.Frame(2,&requested);
    for(int shot=0;shot<10;++shot) {
        room.Command(1,"i 512 2 1 -1 -0.58 0 6.75");
        room.Tick();
        for(int tick=0;tick<7;++tick) room.Tick();
    }
    const auto frame=room.Frame(1,&requested);
    const auto newline=frame.find('\n');
    Check(newline!=std::string::npos,"controller frame");
    Check(frame.substr(0,newline).find("frag ")!=std::string::npos,
          "authoritative frag notice");
    std::puts("KillFeed checks passed");
}
