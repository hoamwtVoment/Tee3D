#include "../server/Lobby.h"
#include <cstdio>
#include <cstdlib>

#define CHECK(test) do { if(!(test)) { std::fprintf(stderr,"Lobby line %d: %s\n",__LINE__,#test); std::exit(1); } } while(false)

int main()
{
    using namespace ninslash;
    Lobby lobby([](std::string_view){return false;});
    std::vector<RoomInfo> rows;
    auto list=[&] { CHECK(ParseRooms(lobby.Request("list").reply,rows)); };
    list();
    CHECK(rows.empty());
    CHECK(!ParseRooms("rooms1 1 4 9 0 4142",rows));
    CHECK(!ParseRooms("rooms1 1 2 1 999 4142",rows));
    CHECK(!ParseRooms("rooms1 1 2 1 0 0a",rows));
    CHECK(!ParseRooms("rooms1 2 1 1 0 41 1 2 0 42",rows));
    CHECK(CreateRequest(" ",ArenaId::DM1).empty());
    for(auto bad:{"join 0","create 14 6162","create 1 ff","join 4 extra","create 1 6162 xx"})
        CHECK(lobby.Request(bad).reply=="invalid");
    const auto create=CreateRequest("空岛 01",ArenaId(314159));
    auto a=lobby.Request(create);
    auto b=lobby.Request(CreateRequest("B",ArenaId::Baseplate));
    auto direct=lobby.Request("quick");
    CHECK(a.game && b.game && direct.game && a.game!=b.game && a.channel!=b.channel);
    CHECK(a.seat==1 && b.seat==1 && direct.seat==1 && direct.channel==1);
    CHECK(a.game->Map()==ArenaId(314159) && b.game->Map()==ArenaId::Baseplate);
    CHECK(lobby.Request(create).reply=="duplicate");
    list();
    CHECK(rows.size()==3 && rows[1].name=="空岛 01" && rows[1].users==1);
    const auto join="join "+std::to_string(rows[1].number);
    auto peer=lobby.Request(join);
    CHECK(peer.game==a.game && peer.seat==2);
    a.game->Command(1,"propose 0 1");
    a.game->Command(1,"vote 1");
    a.game->Command(2,"vote 1");
    lobby.Tick();
    list();
    CHECK(rows[1].map==ArenaId::DM1 && rows[2].map==ArenaId::Baseplate && rows[1].users==2);
    lobby.Leave(a);
    list();
    CHECK(rows[1].users==1);
    lobby.Leave(peer);
    CHECK(lobby.Request(join).reply=="gone");
    auto reopened=lobby.Request(create);
    CHECK(reopened.game && reopened.game->Map()==ArenaId(314159) && lobby.Request(join).reply=="gone");
    list();
    const auto fresh="join "+std::to_string(rows[1].number);
    for(int i=2;i<=8;i++) CHECK(lobby.Request(fresh).seat==i);
    CHECK(lobby.Request(fresh).reply=="full");
    for(int i=3;i<MaxRooms;i++) CHECK(lobby.Request(CreateRequest(std::to_string(i),ArenaId::DM1)).game);
    CHECK(lobby.Request(CreateRequest("last",ArenaId::DM1)).reply=="limit");
    list();
    CHECK(rows.size()==MaxRooms);
    std::puts("Lobby checks passed");
}
