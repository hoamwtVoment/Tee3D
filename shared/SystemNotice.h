#pragma once
#include "Vote.h"
#include <optional>

namespace tee {

// "sys1" is opt-in. Legacy clients receive the same notice rendered in Chinese.
// Names are snapshots, not references to seats that can be reused or renamed.
struct SystemNotice {
    enum Kind { Join, Leave, Kicked, Observe, Return, Forced, Rename, Mute, Unmute,
                WaitTeam, WaitChat, VoteStart, VoteEnd };
    Kind kind{Join};
    int actor{};
    std::string name;
    int seconds{};
    std::string detail; // New nickname or original vote target name.
    Proposal proposal{};
    int target{}; // 0 for maps; otherwise a peer or Death::FirstBot + index.
    VoteOutcome outcome{};
    int yes{},no{};

    std::string Render(FormatFn fmt=Substitute) const;
    std::string Encode() const;
    static std::optional<SystemNotice> Decode(std::string_view line);
};

} // namespace tee
