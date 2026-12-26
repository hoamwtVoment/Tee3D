#include "SystemNotice.h"
#include "Death.h"
#include "PlayerText.h"
#include <sstream>

namespace tee {
namespace {
std::string Label(FormatFn fmt,int id,const std::string &name)
{
    if(id>=Death::FirstBot)
        return fmt("机器人 {0}",{std::to_string(id-Death::FirstBot+1)});
    if(name.empty()) return fmt("玩家 #{0}",{std::to_string(id)});
    return fmt("「{0}」 #{1}",{name,std::to_string(id)});
}
}

std::string SystemNotice::Render(FormatFn fmt) const
{
    const auto who=Label(fmt,actor,name);
    switch(kind) {
    case Join: return fmt("{0} 加入了游戏",{who});
    case Leave: return fmt("{0} 退出了游戏",{who});
    case Kicked: return fmt("{0} 被踢出了房间",{who});
    case Observe: return fmt("{0} 加入了旁观队伍",{who});
    case Return: return fmt("{0} 重新加入了游戏",{who});
    case Forced: return fmt("{0} 被投票移至旁观队伍",{who});
    case Rename: return fmt("{0} 改名为「{1}」",{who,detail});
    case Mute: return fmt("{0} 被禁言 {1} 秒",{who,std::to_string(seconds)});
    case Unmute: return fmt("{0} 已解除禁言",{who});
    case WaitTeam: return fmt("请在 {0} 秒后再切换队伍",{std::to_string(seconds)});
    case WaitChat: return fmt("你已被禁言，还剩 {0} 秒",{std::to_string(seconds)});
    case VoteStart:
    case VoteEnd: {
        const auto subject=VoteSubject(proposal,target ? Label(fmt,target,detail) : detail,fmt);
        if(kind==VoteStart) return fmt("{0} 发起投票 · {1}",{who,subject});
        return VoteSummary(outcome,subject,yes,no,fmt);
    }
    }
    return {};
}

std::string SystemNotice::Encode() const
{
    auto field=[](const std::string &s){ return s.empty() ? "-" : playertext::Encode(s); };
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out<<"sys1 "<<int(kind)<<' '<<actor<<' '<<field(name)<<' '<<seconds<<' '<<field(detail)
       <<' '<<int(proposal)<<' '<<target<<' '<<int(outcome)<<' '<<yes<<' '<<no;
    return out.str();
}

std::optional<SystemNotice> SystemNotice::Decode(std::string_view line)
{
    if(!line.starts_with("sys1 ") || line.size()>288) return {};
    std::istringstream in{std::string(line.substr(5))};
    in.imbue(std::locale::classic());
    SystemNotice e;
    int type,vote,result;
    std::string actorName,other,extra;
    if(!(in>>type>>e.actor>>actorName>>e.seconds>>other>>vote>>e.target>>result>>e.yes>>e.no) ||
       in>>extra) return {};
    auto valid=[](int id){ return (id>=1 && id<=8) || (id>=Death::FirstBot && id<Death::FirstBot+4); };
    if(type<Join || type>VoteEnd || vote<0 || vote>int(Proposal::Spectate) ||
       result<0 || result>int(VoteOutcome::ForcedNo) || !valid(e.actor) ||
       e.seconds<0 || e.seconds>3600 || e.yes<0 || e.yes>8 || e.no<0 || e.no>8-e.yes) return {};
    e.kind=Kind(type);
    e.proposal=Proposal(vote);
    e.outcome=VoteOutcome(result);
    if(e.proposal==Proposal::Map ? e.target!=0 : !valid(e.target)) return {};
    auto read=[](const std::string &token,std::string &value){
        if(token=="-") return true;
        value=playertext::Decode(token,playertext::MaxBytes);
        return !value.empty() && playertext::Name(value)==value;
    };
    if(!read(actorName,e.name) || !read(other,e.detail)) return {};
    if(e.detail.empty() && (e.kind==Rename ||
       ((e.kind==VoteStart || e.kind==VoteEnd) && !e.target))) return {};
    return e;
}

} // namespace tee
