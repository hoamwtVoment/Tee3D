#include "KillFeed.h"
#include "Localization.h"
#include "PlayerText.h"
#include <charconv>
#include <sstream>

namespace tee {
namespace {
std::string DisplayName(int seat,std::string_view encoded)
{
    if(encoded=="-") {
        if(!seat) return i18n::Text("环境");
        if(seat>=Death::FirstBot) return i18n::Format("机器人 {0}",{std::to_string(seat-Death::FirstBot+1)});
        return i18n::Format("玩家 #{0}",{std::to_string(seat)});
    }
    if(!seat || seat>=Death::FirstBot) return {};
    return playertext::Name(playertext::Decode(encoded,playertext::MaxBytes));
}
}

void KillFeed::Push(Entry entry)
{
    if(entries.size()==Limit) entries.pop_front();
    entries.push_back(std::move(entry));
}

void KillFeed::Advance(float dt)
{
    for(auto &entry:entries) entry.age+=dt;
    while(!entries.empty() && entries.front().age>=Lifetime) entries.pop_front();
}

void KillFeed::Local(const Death &event,std::string_view player)
{
    const std::string me=player.empty() ? i18n::Text("你") : std::string(player);
    const bool self=event.victim==Death::Self;
    const bool world=event.cause==Death::World;
    Push({world ? i18n::Text("环境") : me,self ? i18n::Text("你") : DisplayName(event.victim,"-"),event.cause,self && !world});
}

bool KillFeed::Receive(std::string_view notice)
{
    if(!notice.starts_with("frag ") || notice.size()>256) return false;
    notice.remove_prefix(5);
    uint64_t serial{};
    const char *end=notice.data()+notice.size();
    const auto result=std::from_chars(notice.data(),end,serial);
    if(result.ec!=std::errc{} || result.ptr==end || *result.ptr!=' ' || serial<=lastSerial) return false;
    std::istringstream in{std::string(result.ptr,end)};
    in.imbue(std::locale::classic());
    int killer,victim,cause;
    std::string first,second,extra;
    if(!(in>>killer>>victim>>cause>>first>>second) || (in>>extra) ||
       killer<0 || killer>8 || cause<Death::World || cause>=WeaponCount ||
       (killer==0)!=(cause==Death::World) || victim<1 ||
       (victim>8 && (victim<Death::FirstBot || victim>=Death::FirstBot+4))) return false;
    auto a=DisplayName(killer,first),b=DisplayName(victim,second);
    if(a.empty() || b.empty()) return false;
    lastSerial=serial;
    Push({std::move(a),std::move(b),cause,killer==victim});
    return true;
}
} // namespace tee
