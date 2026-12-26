#pragma once
#include "Room.h"
#include "SystemNotice.h"
#include "SnapshotDelta.h"
#include <deque>
#include <functional>
#include <optional>

namespace tee {

// One owner calls these methods on the simulation thread. The transport
// supplies the sender's seat, never an id parsed from the command text.
struct Controller {
    using AuditSink=std::function<void(const std::string &)>;
    explicit Controller(std::function<bool(std::string_view)> verify,AuditSink sink={});
    int Join();
    ArenaId Map() const { return room.map; }
    bool SetStartMap(ArenaId map);
    void Leave(int id);
    bool Kicked(int id) const;
    bool SendKickReason(int id) const;
    void Command(int id,std::string_view line);
    void Tick();
    std::string Frame(int id,bool *notice=nullptr);

private:
    using TickNumber=uint64_t;
    struct Player {
        bool occupied{},kicked{},admin{};
        bool killFeed{},social{},localized{},ninja{},ninjaAudio{},mapChecksum{},announced{},expelled{};
        TickNumber joinedAt{},mutedUntil{};
        TickNumber lastInput{},window{},nextAuth{},nextObserve{},nextVote{},nextChat{},nextChatHint{};
        unsigned commands{};
        uint32_t received{},simulated{};
        std::optional<wire::SnapshotDelta> delta;
        std::string name;
        TickNumber nextRoster{};
        std::deque<std::string> notices;
        void Notify(std::string_view notice);
    };
    struct Ballot {
        Proposal type{};
        SystemNotice subject;
        int target{};
        TickNumber deadline{};
        // 2 = joined after the ballot started; 0 = undecided; +/-1 = cast.
        std::array<int,Room::MaxUsers+1> votes{};
        int yes{},no{},total{};
    };
    std::array<Player,Room::MaxUsers+1> players;
    Room room;
    ArenaId startMap{ArenaId::DM1};
    std::function<bool(std::string_view)> verifyPassword;
    AuditSink audit;
    void Log(std::string_view event,int player=0,int target=0) const;
    TickNumber now{};
    uint64_t killSerial{};
    void PublishDeaths();
    std::optional<Ballot> ballot;

    bool Load(ArenaId map,bool reset);
    void Broadcast(std::string_view text);
    SystemNotice Event(SystemNotice::Kind kind,int id) const;
    void Announce(const SystemNotice &event);
    void AnnounceJoin(int id);
    void SetSpectator(int id,bool observe,bool forced=false);
    void SetMute(int id,int seconds);
    void Remove(int id,bool expelled=false);
    void Propose(int id,int kind,int target);
    void Vote(int id,int choice);
    void Resolve(VoteOutcome result);
    void Apply(Proposal type,int target);
};
} // namespace tee
