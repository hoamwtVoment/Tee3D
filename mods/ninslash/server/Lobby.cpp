#include "Lobby.h"
#include "PlayerText.h"
#include <sstream>

namespace ninslash {
Lobby::Admission Lobby::Request(std::string_view request)
{
    auto response=[](std::string text){ return Admission{nullptr,0,0,std::move(text)}; };
    if(request=="list") {
        std::string rows;
        int count=0;
        for(const auto &h:hosts) if(h.users) {
            ++count;
            rows+="\n"+std::to_string(h.number)+" "+std::to_string(h.users)+" "+
                  std::to_string(int(h.game->Map()))+" "+playertext::Encode(h.name);
        }
        return response("rooms1 "+std::to_string(count)+rows);
    }
    std::istringstream input{std::string(request)};
    input.imbue(std::locale::classic());
    std::string op,encoded,extra,name;
    input>>op;
    int index=-1,map=int(ArenaId::DM1);
    if(request=="quick") {
        index=0;
        name="公共大厅";
    } else if(op=="create") {
        if(!(input>>map>>encoded) || input>>extra || !ValidMap(map)) return response("invalid");
        name=playertext::Decode(encoded,playertext::MaxBytes);
        if(name.empty() || playertext::Name(name)!=name) return response("invalid");
        if(name=="公共大厅") return response("duplicate");
        for(int i=1;i<MaxRooms;++i) {
            if(hosts[i].name==name) return response("duplicate");
            if(!hosts[i].users && index<0) index=i;
        }
        if(index<0) return response("limit");
    } else if(op=="join") {
        int number;
        if(!(input>>number) || input>>extra || number<1) return response("invalid");
        for(int i=0;i<MaxRooms;i++) if(hosts[i].number==number) index=i;
        if(index<0) return response("gone");
    } else return response("invalid");

    auto &host=hosts[index];
    if(!host.game) {
        if(nextNumber==2147483647) return response("limit");
        host={nextNumber++,0,name,std::make_unique<Controller>(verifyPassword)};
    }
    const int id=host.game->Join(ArenaId(map));
    if(!id) return response("full");
    ++host.users;
    const int channel=index*Room::MaxUsers+id;
    const std::string prefix=request=="quick" ? "hello "+std::to_string(id)+" " :
        "joined "+std::to_string(id)+" "+std::to_string(channel)+" ";
    return {host.game.get(),id,channel,prefix+host.name};
}

void Lobby::Leave(const Admission &session)
{
    if(!session.game) return;
    auto &host=hosts[(session.channel-1)/Room::MaxUsers];
    host.game->Leave(session.seat);
    if(--host.users==0) host={};
}

void Lobby::Tick()
{
    for(auto &h:hosts) if(h.users) h.game->Tick();
}
} // namespace ninslash
