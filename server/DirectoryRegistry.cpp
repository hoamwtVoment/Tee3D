#include "DirectoryRegistry.h"
#include <algorithm>

namespace tee::directory {
using namespace std::chrono_literals;

void Registry::Expire(Time now)
{
    const auto stale=[now](const auto &pair){ return pair.second.expiry<=now; };
    std::erase_if(challenges,stale);
    std::erase_if(listings,stale);
}

std::string Registry::Handle(Endpoint from,std::string_view data,Time now,std::string_view randomToken)
{
    if(!from.Valid() || data.size()>PacketLimit) return {};
    if(data.starts_with("T3Q1") && data.size()==PacketLimit) {
        std::vector<Entry> result;
        for(const auto &[addr,listing]:listings)
            if(listing.expiry>now && (addr.Public() || !from.Public())) result.push_back(listing.entry);
        return Reply(data,result);
    }
    if(data.starts_with(Heartbeat) && data.size()==4+TokenSize && randomToken.size()==TokenSize) {
        if(challenges.size()>=MaxRooms*2 && !challenges.contains(from)) return {};
        challenges[from]={now+4s,std::string(randomToken)};
        return std::string(Challenge)+std::string(randomToken);
    }
    if(!data.starts_with(Register) || data.size()<=4+TokenSize) return {};
    const auto it=challenges.find(from);
    if(it==challenges.end() || it->second.expiry<=now || it->second.token!=data.substr(4,TokenSize)) return {};
    challenges.erase(it);
    auto entry=ParseDescription(data.substr(4+TokenSize));
    if(!entry) return {};
    // Only the operator may map a co-hosted room to its public address.
    if(localIp && (from.ip>>24)==127) from.ip=localIp;
    if(!listings.contains(from) && (listings.size()>=MaxRooms ||
       std::count_if(listings.begin(),listings.end(),[&](const auto &p){return p.first.ip==from.ip;})>=8))
        return {};
    entry->address=from;
    listings[from]={now+35s,std::move(*entry)};
    return {};
}
} // namespace tee::directory
