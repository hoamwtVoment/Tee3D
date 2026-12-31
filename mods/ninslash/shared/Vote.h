#pragma once
#include <string>

namespace ninslash {
enum class Proposal { Map, Kick, Spectate };
enum class VoteOutcome { Passed, Rejected, Timeout, Cancelled, ForcedYes, ForcedNo };

inline bool VotePassed(VoteOutcome result)
{
    return result==VoteOutcome::Passed || result==VoteOutcome::ForcedYes;
}

inline std::string VoteSubject(Proposal kind,const std::string &target)
{
    if(kind==Proposal::Map) return "更换地图："+target;
    if(kind==Proposal::Kick) return "踢出玩家："+target;
    return "移至旁观："+target;
}

inline std::string VoteSummary(VoteOutcome result,const std::string &subject,int yes,int no)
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
    return std::string(label)+" · "+subject+"（"+std::to_string(yes)+" 赞成，"+std::to_string(no)+" 反对）";
}

struct Vote {
    bool active{};
    Proposal type{};
    int target{};
    float remaining{};
    int yes{},no{},total{},choice{};
};
} // namespace ninslash
