#pragma once
#include "MessageFormat.h"

namespace tee {
enum class Proposal { Map, Kick, Spectate };
enum class VoteOutcome { Passed, Rejected, Timeout, Cancelled, ForcedYes, ForcedNo };

inline bool VotePassed(VoteOutcome result)
{
    return result==VoteOutcome::Passed || result==VoteOutcome::ForcedYes;
}

inline std::string VoteSubject(Proposal kind,const std::string &target,FormatFn fmt=Substitute)
{
    if(kind==Proposal::Map) return fmt("更换地图：{0}",{target});
    if(kind==Proposal::Kick) return fmt("踢出玩家：{0}",{target});
    return fmt("移至旁观：{0}",{target});
}

inline std::string VoteSummary(VoteOutcome result,const std::string &subject,int yes,int no,FormatFn fmt=Substitute)
{
    const char *label="投票已取消";
    switch(result) {
    case VoteOutcome::Passed: label="投票通过"; break;
    case VoteOutcome::Rejected: label="投票未通过"; break;
    case VoteOutcome::Timeout: label="投票超时"; break;
    case VoteOutcome::Cancelled: break;
    case VoteOutcome::ForcedYes: label="管理员强制通过投票"; break;
    case VoteOutcome::ForcedNo: label="管理员强制否决投票"; break;
    }
    return fmt("{0} · {1}（{2} 赞成，{3} 反对）",{fmt(label,{}),subject,std::to_string(yes),std::to_string(no)});
}

struct Vote {
    bool active{};
    Proposal type{};
    int target{};
    float remaining{};
    int yes{},no{},total{},choice{};
};
} // namespace tee
