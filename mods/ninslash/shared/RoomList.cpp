#include "RoomList.h"
#include "PlayerText.h"
#include <sstream>

namespace ninslash {
std::string CreateRequest(std::string_view name,ArenaId map)
{
    const auto clean=playertext::Name(name);
    if(clean.empty() || !ValidMap(int(map))) return {};
    return "create "+std::to_string(int(map))+" "+playertext::Encode(clean);
}

bool ParseRooms(const std::string &packet,std::vector<RoomInfo> &rooms)
{
    if(packet.size()>2048) return false;
    std::istringstream stream(packet);
    stream.imbue(std::locale::classic());
    std::string header,encoded;
    int count;
    if(!(stream>>header>>count) || header!="rooms1" || count<0 || count>MaxRooms) return false;
    std::vector<RoomInfo> parsed;
    for(int i=0;i<count;i++) {
        RoomInfo row;
        int map;
        if(!(stream>>row.number>>row.users>>map>>encoded) || row.number<1 ||
           !ValidMap(map) || row.users<1 || row.users>8) return false;
        row.name=playertext::Decode(encoded,playertext::MaxBytes);
        if(row.name.empty() || row.name!=playertext::Name(row.name)) return false;
        for(auto &other:parsed) if(other.number==row.number) return false;
        row.map=ArenaId(map);
        parsed.push_back(std::move(row));
    }
    if(stream>>encoded) return false;
    rooms=std::move(parsed);
    return true;
}
} // namespace ninslash
