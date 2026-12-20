#include "DirectoryRegistry.h"
#include <cstdio>
#include <cstdlib>

#define CHECK(condition) do { if(!(condition)) { \
    std::fprintf(stderr,"DirectoryTests line %d: %s\n",__LINE__,#condition); std::exit(1); \
} } while(false)

int main()
{
    using namespace tee::directory;
    using namespace std::chrono_literals;
    Registry registry;
    Registry::Time now{};
    const Endpoint game{0x7f000001,21451},other{0x7f000001,21452},client{0x7f000001,33333};
    const std::string token(TokenSize,'x');
    const auto q=Query(token,0);
    const auto heartbeat=std::string(Heartbeat)+std::string(TokenSize,0);
    const auto confirm=std::string(Register)+token;
    const std::string info="2 8 DM DM1 测试 Room";
    auto list=[&]{
        auto page=ParsePage(q,registry.Handle(client,q,now,{}));
        CHECK(page && !page->more);
        return page->rooms;
    };
    CHECK(list().empty() && game.Text()=="127.0.0.1:21451");
    CHECK(registry.Handle(game,heartbeat,now,token)==std::string(Challenge)+token);
    registry.Handle(other,confirm+info,now,{});
    registry.Handle(game,std::string(Register)+std::string(TokenSize,'y')+info,now,{});
    CHECK(list().empty());
    registry.Handle(game,confirm+info,now,{});
    auto rooms=list();
    CHECK(rooms.size()==1 && rooms[0].address==game && rooms[0].players==2);
    CHECK(rooms[0].name=="测试 Room" && Describe(rooms[0])==info);
    registry.Handle(game,confirm+"1 8 DM DM1 Replay",now,{});
    CHECK(list()[0].players==2);
    now+=15s;
    registry.Handle(game,heartbeat,now,token);
    registry.Handle(game,confirm+"0 8 DM Baseplate Test",now,{});
    now+=21s;
    registry.Expire(now);
    CHECK(list().size()==1 && list()[0].players==0 && list()[0].map=="Baseplate");
    registry.Handle(other,heartbeat,now,token);
    registry.Handle(other,confirm+info,now+5s,{});
    CHECK(list().size()==1);
    now+=14s;
    registry.Expire(now);
    CHECK(list().empty());
    for(auto line:{"9 8 DM DM1 Test","0 0 DM DM1 Test","1 8 DM DM1 ","2 4 DM B\n1 Test",
                   "1 8 DM DM1 a\nb","0 8 DM DM1 \xff","0 8 DM DM1 0123456789ABCDEFG"})
        CHECK(!ParseDescription(line));
    for(int i=1;i<=PageSize;++i) {
        auto next=rooms.front();
        next.address.port+=uint16_t(i);
        rooms.push_back(next);
    }
    auto packet=Reply(q,rooms);
    CHECK(packet.size()<=q.size());
    auto page=ParsePage(q,packet);
    CHECK(page && page->more && page->rooms.size()==PageSize);
    const auto next=Query(token,1);
    CHECK(!ParsePage(next,packet) && !ParsePage(Query(std::string(TokenSize,'z'),0),packet));
    CHECK(!ParsePage(q,packet.substr(0,packet.size()-1)));
    page=ParsePage(next,Reply(next,rooms));
    CHECK(page && !page->more && page->rooms.size()==1 && page->rooms[0].address==rooms.back().address);
    CHECK(Reply(q.substr(0,50),rooms).empty());
    Registry hosted(0xcb007101);
    hosted.Handle(game,heartbeat,now,token);
    hosted.Handle(game,confirm+info,now,{});
    const Endpoint outside{0xc0000201,1234};
    page=ParsePage(q,hosted.Handle(outside,q,now,{}));
    CHECK(page && page->rooms.size()==1 && page->rooms[0].address.Text()=="203.0.113.1:21451");
    return 0;
}
