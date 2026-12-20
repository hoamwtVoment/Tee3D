#include "Directory.h"
#include "PlayerText.h"
#include <algorithm>
#include <charconv>

namespace tee::directory {
namespace {
constexpr size_t Header=4+TokenSize+1;

template<class T>
bool Number(std::string_view &line,T &value)
{
    const auto split=line.find(' ');
    if(split==line.npos || split==0) return false;
    const auto end=line.data()+split;
    const auto r=std::from_chars(line.data(),end,value);
    if(r.ec!=std::errc{} || r.ptr!=end) return false;
    line.remove_prefix(split+1);
    return true;
}

bool Label(std::string_view &line,std::string &out)
{
    const auto split=line.find(' ');
    if(split==line.npos || split==0 || split>12 ||
       line.substr(0,split).find_first_not_of("0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_-.")!=line.npos)
        return false;
    out=line.substr(0,split);
    line.remove_prefix(split+1);
    return true;
}
} // namespace

std::string Endpoint::Text() const
{
    return std::to_string(ip>>24)+"."+std::to_string(ip>>16&255)+"."+
           std::to_string(ip>>8&255)+"."+std::to_string(ip&255)+":"+std::to_string(port);
}

bool Endpoint::Valid() const
{
    return port>=1024 && ip>>24 && (ip>>24)<224;
}

bool Endpoint::Public() const
{
    const auto a=ip>>24,b=ip>>16&255;
    return Valid() && a!=127 && a!=10 && !(a==172 && b>=16 && b<=31) &&
        !(a==192 && b==168) && !(a==169 && b==254) && !(a==100 && b>=64 && b<=127);
}

std::string Describe(const Entry &e)
{
    return std::to_string(e.players)+" "+std::to_string(e.capacity)+" "+e.mode+" "+e.map+" "+e.name;
}

std::optional<Entry> ParseDescription(std::string_view line)
{
    Entry e;
    if(!Number(line,e.players) || !Number(line,e.capacity) || e.players<0 ||
       e.capacity<1 || e.capacity>255 || e.players>e.capacity ||
       !Label(line,e.mode) || !Label(line,e.map) || line.empty() || playertext::Name(line)!=line)
        return {};
    e.name=line;
    return e;
}

std::string Query(std::string_view nonce,int page)
{
    if(nonce.size()!=TokenSize || page<0 || page>=MaxRooms/PageSize) return {};
    std::string result="T3Q1";
    result+=nonce;
    result+=char(page);
    // Bound replies to one MTU-sized request, even for a full directory.
    result.resize(PacketLimit);
    return result;
}

std::string Reply(std::string_view query,const std::vector<Entry> &rooms)
{
    if(query.size()!=PacketLimit || !query.starts_with("T3Q1") || rooms.size()>MaxRooms) return {};
    const size_t first=static_cast<unsigned char>(query[Header-1])*PageSize;
    if(first>=MaxRooms) return {};
    const auto last=std::min(first+PageSize,rooms.size());
    std::string result="T3L1";
    result+=query.substr(4,Header-4);
    result+=last<rooms.size() ? '+' : '.';
    for(size_t i=first;i<last;++i) {
        const auto &e=rooms[i];
        result+=std::to_string(e.address.ip)+" "+std::to_string(e.address.port)+" "+Describe(e)+"\n";
    }
    if(result.size()>PacketLimit) return {};
    return result;
}

std::optional<Page> ParsePage(std::string_view query,std::string_view packet)
{
    if(query.size()!=PacketLimit || packet.size()<=Header || packet.size()>PacketLimit ||
       !packet.starts_with("T3L1") || packet.substr(4,Header-4)!=query.substr(4,Header-4) ||
       (packet[Header]!='+' && packet[Header]!='.')) return {};
    Page page;
    page.more=packet[Header]=='+';
    packet.remove_prefix(Header+1);
    while(!packet.empty()) {
        const auto nl=packet.find('\n');
        if(nl==packet.npos || page.rooms.size()==PageSize) return {};
        auto line=packet.substr(0,nl);
        packet.remove_prefix(nl+1);
        Endpoint address;
        if(!Number(line,address.ip) || !Number(line,address.port) || !address.Valid()) return {};
        auto e=ParseDescription(line);
        if(!e) return {};
        e->address=address;
        page.rooms.push_back(std::move(*e));
    }
    if(page.more && page.rooms.size()!=PageSize) return {};
    return page;
}
} // namespace tee::directory
