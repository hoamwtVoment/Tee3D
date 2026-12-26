#include "Controller.h"
#include "Protocol.h"
#include "Tuning.h"
#include "PlayerText.h"
#include <charconv>
#include <iomanip>
#include <sstream>

namespace tee {
namespace {
constexpr uint64_t Second=uint64_t(tuning::TickRate);
constexpr int BotId=Death::FirstBot;

// Parse borrowed spans. No transcript of console commands or passwords
// is kept on the server. Chat is explicitly encoded as UTF-8 hex.
struct Words {
    std::array<std::string_view,9> token{};
    size_t count{};
    explicit Words(std::string_view line)
    {
        while(!line.empty()) {
            const size_t start=line.find_first_not_of(' ');
            if(start==line.npos) break;
            if(count==token.size()) { count=0; break; }
            line.remove_prefix(start);
            const size_t end=line.find(' ');
            token[count++]=line.substr(0,end);
            if(end==line.npos) break;
            line.remove_prefix(end);
        }
    }

    template<class T> bool Read(size_t index,T &out) const
    {
        const auto word=token[index];
        if(word.empty()) return false;
        const auto end=word.data()+word.size();
        auto result=std::from_chars(word.data(),end,out);
        return result.ec==std::errc{} && result.ptr==end;
    }
};

bool Controls(Room::Seat &seat,const Words &args)
{
    int mask,slot,view,emote;
    float yaw,pitch,zoom;
    if((args.count!=8 && args.count!=9) || !args.Read(1,mask) || !args.Read(2,slot) ||
       !args.Read(3,view) || !args.Read(4,emote) || !args.Read(5,yaw) ||
       !args.Read(6,pitch) || !args.Read(7,zoom)) return false;
    if(!(mask>=0 && mask<=4095 && slot>=0 && slot<=WeaponCount &&
         view>=0 && view<=2 && emote>=-1 && emote<16 &&
         yaw>=-3.142f && yaw<=3.142f && pitch>=-1.571f && pitch<=1.571f &&
         zoom>=4.649f && zoom<=11.f)) return false;

    Simulation &s=seat.game;
    seat.typing=(mask&2048)!=0;
    InputFrame &in=s.inputFrame;
    s.yaw=yaw;
    s.pitch=pitch;
    s.cameraDistance=zoom;
    s.firstPerson=view==1;
    s.shoulderView=view==2;
    int bit=1;
    for(int key:std::array<int,6>{'W','A','S','D',VK_SPACE,VK_CONTROL}) {
        in.keysDown[key]=(mask&bit)!=0;
        bit*=2;
    }
    // Multiple packets can arrive per tick. Keep press edges even when
    // the button was already released by the most recent packet.
    in.keysPressed[VK_SPACE]|=(mask&64)!=0;
    in.mouseDown[0]=(mask&128)!=0;
    in.mouseDown[1]=(mask&256)!=0;
    in.mousePressed[0]|=(mask&512)!=0;
    in.mousePressed[1]|=(mask&1024)!=0;
    if(slot>0)
        for(int i=1;i<=WeaponCount;++i) in.keysPressed['0'+i]=i==slot;
    if(emote>=0 && !s.spectator && s.respawn<=0) {
        seat.emote=emote;
        seat.emoteLeft=2.15f;
    }
    return true;
}
} // namespace

Controller::Controller(std::function<bool(std::string_view)> verify,AuditSink sink)
    : verifyPassword(std::move(verify)),audit(std::move(sink)) {}

// Only internal event names and seat IDs reach the sink, never command lines,
// player names, addresses, chat messages or authentication material.
void Controller::Log(std::string_view event,int player,int target) const
{
    if(!audit) return;
    std::string text="tick="+std::to_string(now)+" event="+std::string(event);
    if(player) text+=" player="+std::to_string(player);
    if(target) text+=" target="+std::to_string(target);
    audit(text);
}

void Controller::Player::Notify(std::string_view notice)
{
    if(notices.size()>=32) notices.pop_front();
    notices.emplace_back(notice);
}

void Controller::Broadcast(std::string_view text)
{
    for(Player &p:players) if(p.occupied && !p.kicked) p.Notify(text);
}

SystemNotice Controller::Event(SystemNotice::Kind kind,int id) const
{
    SystemNotice notice;
    notice.kind=kind;
    notice.actor=id;
    if(id>=1 && id<=Room::MaxUsers) notice.name=players[id].name;
    return notice;
}

void Controller::Announce(const SystemNotice &event)
{
    const auto legacy="system "+event.Render(),localized=event.Encode();
    for(auto &p:players) if(p.occupied && !p.kicked && p.social)
        p.Notify(p.localized ? localized : legacy);
}

void Controller::AnnounceJoin(int id)
{
    if(players[id].announced) return;
    players[id].announced=true;
    Announce(Event(SystemNotice::Join,id));
}

void Controller::SetSpectator(int id,bool observe,bool forced)
{
    if(Kicked(id)) return;
    auto &p=players[id];
    if(forced) p.nextObserve=now+10*Second;
    if(room.seats[id].game.spectator==observe) return;
    if(!forced) {
        if(now<p.nextObserve) {
            const auto left=(p.nextObserve-now+Second-1)/Second;
            auto event=Event(SystemNotice::WaitTeam,id);
            event.seconds=int(left);
            if(p.social) p.Notify(p.localized ? event.Encode() : "system "+event.Render());
            else p.Notify("Please wait before switching.");
            return;
        }
        p.nextObserve=now+Second/2;
    }
    room.Observe(id,observe);
    Announce(Event(forced ? SystemNotice::Forced :
                   observe ? SystemNotice::Observe : SystemNotice::Return,id));
}

void Controller::SetMute(int id,int seconds)
{
    auto &target=players[id];
    target.mutedUntil=seconds ? now+Second*seconds : 0;
    auto event=Event(seconds ? SystemNotice::Mute : SystemNotice::Unmute,id);
    event.seconds=seconds;
    Announce(event);
    if(!target.social) target.Notify(event.Render());
}

bool Controller::Load(ArenaId map,bool reset)
{
    if(!room.Load(map,reset)) {
        Log("map_load_failed");
        return false;
    }
    Resolve(VoteOutcome::Cancelled);
    Log(std::string("map_loaded map=")+ArenaName(map));
    return true;
}

bool Controller::SetStartMap(ArenaId map)
{
    if(!Load(map,true)) return false;
    startMap=map;
    return true;
}

int Controller::Join()
{
    int slot=0;
    bool empty=true;
    for(int id=1;id<=Room::MaxUsers;++id) {
        if(!slot && !players[id].occupied) slot=id;
        if(!Kicked(id)) empty=false;
    }
    if(!slot) return 0;
    if(empty) {
        if(!Load(startMap,true)) return 0;
        room.SetRules({});
    }
    room.Join(slot);
    Player &p=players[slot];
    p.occupied=true;
    p.joinedAt=p.lastInput=p.window=now;
    Log("join",slot);
    return slot;
}

bool Controller::Kicked(int id) const
{
    return id<1 || id>Room::MaxUsers || !players[id].occupied || players[id].kicked;
}

bool Controller::SendKickReason(int id) const
{
    return id>=1 && id<=Room::MaxUsers && players[id].social && players[id].expelled;
}

void Controller::Remove(int id,bool expelled)
{
    if(Kicked(id)) return;
    // Reserve the slot until the transport closes this connection. In
    // particular, its final Leave must not remove a newer occupant.
    players[id].kicked=true;
    players[id].expelled=expelled;
    Log(expelled ? "expelled" : "leave",id);
    if(players[id].announced || expelled)
        Announce(Event(expelled ? SystemNotice::Kicked : SystemNotice::Leave,id));
    for(auto &p:players) p.nextRoster=0;
    room.Leave(id);
    if(ballot && (ballot->votes[id]!=2 || ballot->target==-id)) Resolve(VoteOutcome::Cancelled);
}

void Controller::Leave(int id)
{
    if(id<1 || id>Room::MaxUsers) return;
    Remove(id);
    players[id]={};
}

void Controller::Apply(Proposal type,int target)
{
    if(type==Proposal::Map) {
        Load(ArenaId(target),false);
    } else if(target>=0) {
        room.BotAction(target,type==Proposal::Kick);
        Announce(Event(type==Proposal::Kick ? SystemNotice::Kicked : SystemNotice::Forced,BotId+target));
    } else if(type==Proposal::Kick) {
        Remove(-target,true);
    } else {
        SetSpectator(-target,true,true);
    }
}

void Controller::Propose(int id,int kind,int target)
{
    Player &p=players[id];
    if(ballot || now<p.nextVote) {
        if(p.social) p.Notify(ballot ? "system 已有投票正在进行" : "system 发起投票过于频繁，请稍后再试");
        else p.Notify("Vote already running or cooling down.");
        return;
    }
    if(kind<0 || kind>int(Proposal::Spectate)) return;
    const auto type=Proposal(kind);
    if(type==Proposal::Map) {
        if(target==int(room.map)) return;
        if(!ArenaMaps().Find(ArenaId(target))) {
            p.Notify(p.localized ? "system 服务器未安装这张地图" : "Map not installed on this server.");
            return;
        }
    } else if(target<0) {
        if(target < -Room::MaxUsers || -target==id || Kicked(-target) ||
           (type==Proposal::Spectate && room.seats[-target].game.spectator)) return;
    } else {
        if(target>=room.BotCount()) return;
        const Bot bot=room.Snapshot(id).bots[target];
        if(bot.kicked || (type==Proposal::Spectate && bot.spectator)) return;
    }
    Ballot &b=ballot.emplace(Ballot{});
    b.type=type;
    b.target=target;
    b.deadline=now+15*Second;
    b.votes.fill(2);
    for(int peer=1;peer<=Room::MaxUsers;++peer) {
        if(Kicked(peer)) continue;
        b.votes[peer]=0;
        ++b.total;
    }
    p.nextVote=now+3*Second;
    // Keep the original subject even if a player renames or disconnects.
    b.subject=Event(SystemNotice::VoteStart,id);
    b.subject.proposal=type;
    if(type==Proposal::Map) b.subject.detail=ArenaName(ArenaId(target));
    else {
        b.subject.target=target<0 ? -target : BotId+target;
        if(target<0) b.subject.detail=players[-target].name;
    }
    Announce(b.subject);
}

void Controller::Vote(int id,int choice)
{
    if(!ballot || ballot->votes[id]!=0) return;
    Ballot &b=*ballot;
    b.votes[id]=choice;
    if(choice==1) ++b.yes;
    else ++b.no;
    if(b.yes*2>b.total) Resolve(VoteOutcome::Passed);
    else if(b.no*2>=b.total) Resolve(VoteOutcome::Rejected);
    else if(players[id].social) players[id].Notify(choice==1 ? "system 你投了赞成票" : "system 你投了反对票");
}

void Controller::Resolve(VoteOutcome result)
{
    if(!ballot) return;
    const Ballot b=*ballot;
    ballot.reset();
    const bool passed=VotePassed(result);
    auto end=b.subject;
    end.kind=SystemNotice::VoteEnd;
    end.outcome=result;
    end.yes=b.yes;
    end.no=b.no;
    Announce(end);
    if(passed) Apply(b.type,b.target);
    for(auto &p:players) if(p.occupied && !p.kicked && !p.social)
        p.Notify(passed ? "Vote passed." : "Vote rejected.");
}

void Controller::Command(int id,std::string_view line)
{
    if(Kicked(id)) return;
    Player &p=players[id];
    if(now-p.window>=Second) { p.window=now; p.commands=0; }
    if(++p.commands>160 || line.size()>512 ||
       std::any_of(line.begin(),line.end(),[](unsigned char c){return c<32 || c>126;})) {
        Log("invalid_or_excess_input",id);
        Remove(id);
        return;
    }
    const Words words(line);
    if(!words.count) return;
    const auto cmd=words.token[0],arg=words.token[1];
    const size_t n=words.count-1;
    if(cmd=="i") {
        if(n==1 && arg=="kill1") { p.killFeed=true; return; }
        if(n==1 && arg=="ninjaaudio1") { p.ninjaAudio=true; return; }
        if(n==1 && arg=="ninja1") { p.ninja=true; return; }
        if(n==1 && arg=="map1") { p.mapChecksum=true; return; }
        if(n==1 && arg=="sys1") { p.localized=true; return; }
        if(n==1 && arg=="social1") {
            p.social=true;
            return;
        }
        // An older room ignores this non-movement input and keeps sending
        // full frames. Clients that never opt in are unchanged.
        if(n==1 && arg=="delta1") {
            if(!p.delta) p.delta.emplace();
            return;
        }
        uint32_t sequence=0;
        if(words.count==9 && (!words.Read(8,sequence) || sequence<=p.received)) return;
        if(Controls(room.seats[id],words)) {
            p.lastInput=now;
            if(sequence) p.received=sequence;
        }
    } else if(cmd=="name" && n==1) {
        const auto name=playertext::Name(playertext::Decode(arg,playertext::MaxBytes));
        if(name.empty() || p.name==name) return;
        auto rename=Event(SystemNotice::Rename,id);
        rename.detail=name;
        p.name=name;
        if(p.announced) Announce(rename);
        else AnnounceJoin(id);
        for(auto &user:players) user.nextRoster=0;
    } else if(cmd=="chat") {
        const bool tooFast=now<p.nextChat;
        if(n!=1 || tooFast || playertext::Decode(arg,playertext::MaxChat).empty()) {
            if(p.social && now>=p.nextChatHint) {
                p.Notify(tooFast ? "system 消息未发送：发言太快，请稍后再试" :
                                   "system 消息未发送：内容无效或过长");
                p.nextChatHint=now+Second;
            }
            return;
        }
        p.nextChat=now+7*Second/10;
        if(now<p.mutedUntil) {
            const auto left=(p.mutedUntil-now+Second-1)/Second;
            auto event=Event(SystemNotice::WaitChat,id);
            event.seconds=int(left);
            p.Notify(p.social && p.localized ? event.Encode() : std::string(p.social ? "system " : "")+event.Render());
            return;
        }
        Broadcast("chat "+std::to_string(id)+" "+std::string(arg));
    } else if(cmd=="observe" && n==1 && (arg=="0" || arg=="1")) {
        SetSpectator(id,arg=="1");
    } else if(cmd=="propose" && n==2) {
        int kind,target;
        if(words.Read(1,kind) && words.Read(2,target)) Propose(id,kind,target);
    } else if(cmd=="vote" && n==1 && (arg=="1" || arg=="-1")) {
        Vote(id,arg=="1" ? 1 : -1);
    } else if(cmd=="rcon_logout" && !n) {
        if(p.admin) Log("admin_logout",id);
        p.admin=false;
        p.Notify("RCON logged out.");
    } else if(cmd=="rcon_auth") {
        if(now<p.nextAuth) { p.Notify("Please wait before trying again."); return; }
        p.nextAuth=now+2*Second;
        p.admin=n==1 && verifyPassword && verifyPassword(arg);
        Log(p.admin ? "admin_login" : "admin_rejected",id);
        p.Notify(p.admin ? "RCON authenticated." : "RCON rejected.");
    } else if(!p.admin) {
        p.Notify("Admin only. Use rcon_auth <password>.");
    } else if(cmd=="tune" || cmd=="tune_reset") {
        auto rules=room.Rules();
        std::string feedback;
        if(cmd=="tune_reset" && !n) {
            rules={};
            feedback="Tuning reset.";
        } else if(cmd!="tune" || n!=2) {
            p.Notify("Use tune <name> <value> or tune_reset.");
            return;
        } else if(!tuning::Edit(rules,arg,words.token[2],feedback)) {
            p.Notify(feedback);
            return;
        }
        room.SetRules(rules);
        Log(cmd=="tune" ? "tune" : "tune_reset",id);
        p.Notify(feedback);
    } else if(cmd=="mute_chat" || cmd=="unmute_chat") {
        const bool mute=cmd=="mute_chat";
        int who,seconds=60;
        if((n!=1 && !(mute && n==2)) || !words.Read(1,who) || who==id || Kicked(who) ||
           (n==2 && (!words.Read(2,seconds) || seconds<1 || seconds>3600))) {
            p.Notify("Use mute_chat <player id> [1-3600] or unmute_chat <player id>.");
        } else if(!mute && !players[who].mutedUntil) {
            p.Notify("Player is not muted.");
        } else {
            SetMute(who,mute ? seconds : 0);
            Log(mute ? "mute_chat" : "unmute_chat",id,who);
            if(!p.social) p.Notify(mute ? "Player muted." : "Player unmuted.");
        }
    } else if(cmd=="give" && n==1 && arg=="ninja" && p.ninja) {
        auto &game=room.seats[id].game;
        if(game.respawn>0 || game.spectator) { p.Notify("Join or respawn first."); return; }
        game.allowNinja=true;
        game.GiveNinja();
        Log("give_ninja",id);
        p.Notify("Ninja equipped.");
    } else if(cmd=="give" && n==1 && arg=="all") {
        room.Give(id);
        Log("give_all",id);
        p.Notify("Inventory refilled.");
    } else if(cmd=="respawn" && !n) {
        room.Respawn(id);
        Log("respawn",id);
    } else if(cmd=="reset" && !n) {
        Log("reset",id);
        if(Load(room.map,true)) Broadcast("Room reset.");
        else p.Notify("Map load failed.");
    } else if(cmd=="kick" && n==1) {
        int who;
        if(words.Read(1,who) && who!=id &&
           (!Kicked(who) || (who>=BotId && who<BotId+room.BotCount()))) {
            Resolve(VoteOutcome::Cancelled);
            Apply(Proposal::Kick,who<=Room::MaxUsers ? -who : who-BotId);
            Log("kick",id,who);
            p.Notify("Player removed.");
        } else p.Notify("Invalid player ID.");
    } else if(cmd=="force_vote" && n==1 && (arg=="yes" || arg=="no")) {
        if(!ballot) p.Notify("No active vote.");
        else Log(arg=="yes" ? "force_vote_yes" : "force_vote_no",id);
        Resolve(arg=="yes" ? VoteOutcome::ForcedYes : VoteOutcome::ForcedNo);
    } else if(cmd=="map" && n==1) {
        const auto *entry=ArenaMaps().Find(arg);
        if(!entry) {
            p.Notify("Map not installed on this server.");
            return;
        }
        Log("change_map",id);
        if(Load(entry->id,false)) Broadcast("Map changed.");
        else p.Notify("Map load failed.");
    }
}

void Controller::PublishDeaths()
{
    // Reliable notices, not a field on interpolated snapshots. Include the
    // names at the time of death in case a slot is reused before delivery.
    const auto name=[&](int id) -> std::string {
        if(id<=0 || id>Room::MaxUsers || players[id].name.empty()) return "-";
        return playertext::Encode(players[id].name);
    };
    for(int id=1;id<=Room::MaxUsers;++id) {
        if(Kicked(id)) continue;
        for(const auto &death:room.seats[id].game.deaths) {
            const int killer=death.cause==Death::World ? 0 : id;
            const int victim=death.victim==Death::Self ? id : death.victim;
            const auto line="frag "+std::to_string(++killSerial)+" "+std::to_string(killer)+" "+
                std::to_string(victim)+" "+std::to_string(death.cause)+" "+name(killer)+" "+name(victim);
            for(auto &viewer:players)
                if(viewer.occupied && !viewer.kicked && viewer.killFeed && (death.cause!=Ninja || viewer.ninja)) viewer.Notify(line);
        }
    }
}

void Controller::Tick()
{
    ++now;
    if(ballot && now>=ballot->deadline) Resolve(VoteOutcome::Timeout);
    for(int id=1;id<=Room::MaxUsers;++id) {
        if(Kicked(id)) continue;
        const auto &p=players[id];
        room.seats[id].game.allowNinja=p.ninja;
        const auto idle=now-p.lastInput;
        if(idle>8*Second) { Log("timeout",id); Remove(id); continue; }
        if(idle>Second/2) {
            room.seats[id].game.inputFrame={};
            room.seats[id].typing=false;
        }
        // Wait for a name before announcing a new connection. Legacy
        // clients that don't send one still get a stable seat label.
        if(!p.announced && now-p.joinedAt>=2*Second) AnnounceJoin(id);
        if(p.mutedUntil && now>=p.mutedUntil) SetMute(id,0);
    }
    room.Tick();
    PublishDeaths();
    // The transport can collect inputs between ticks. Acknowledge only
    // commands already represented in the authoritative positions.
    for(auto &p:players) p.simulated=p.received;
}

std::string Controller::Frame(int id,bool *notice)
{
    if(Kicked(id)) return {};
    std::ostringstream header;
    header.imbue(std::locale::classic());
    header<<int(room.map)<<' ';
    if(ballot) {
        const Ballot &b=*ballot;
        header<<int(b.type)<<' '<<b.target<<' '<<std::fixed<<std::setprecision(4)
              <<double(b.deadline-now)/Second<<' '<<b.yes<<' '<<b.no<<' '
              <<b.total<<' '<<b.votes[id]<<' ';
    } else header<<"0 0 0 0 0 0 0 ";
    auto &notices=players[id].notices;
    auto &viewer=players[id];
    if(viewer.mapChecksum) {
        const auto *entry=ArenaMaps().Find(room.map);
        if(!entry) return {};
        header<<"map1 "<<entry->checksum<<' ';
    }
    if(notice) *notice=!notices.empty() || (!viewer.name.empty() && now>=viewer.nextRoster);
    // Only clients that sent a name understand this notice. Full rosters
    // clear reused seats; repeat in case a snapshot was lost on a slow PC.
    if(!notices.empty()) header<<notices.front();
    else if(!viewer.name.empty() && now>=viewer.nextRoster) {
        header<<"names";
        for(int peer=1;peer<=Room::MaxUsers;++peer) {
            if(!Kicked(peer) && !players[peer].name.empty())
                header<<' '<<peer<<':'<<playertext::Encode(players[peer].name);
        }
        viewer.nextRoster=now+4*Second;
    }
    header<<'\n';
    auto snapshot=room.Snapshot(id);
    if(!viewer.ninja) {
        std::erase_if(snapshot.pickups,[](const Pickup &item){ return item.weapon==Ninja; });
        for(auto &b:snapshot.bots) if(b.weapon==Ninja) b.weapon=Hammer;
    }
    // The first ninja1 client rejects unknown cue IDs in the entire frame.
    if(!viewer.ninjaAudio) {
        std::erase_if(snapshot.sounds,[](const SoundEvent &s){
            return s.cue==Cue::NinjaAttack || s.cue==Cue::NinjaHit;
        });
        for(auto &s:snapshot.sounds) if(s.cue==Cue::NinjaPickup) s.cue=Cue::Pickup;
    }
    wire::Writer frame{header.str()};
    try {
        wire::Transfer(frame,snapshot);
        if(viewer.simulated) wire::PredictionState(frame,snapshot,viewer.simulated);
        if(viewer.simulated && viewer.social) wire::SocialState(frame,snapshot);
    } catch(const wire::Reader::Invalid &) {
        // Never put a truncated snapshot on the wire.
        return {};
    }
    if(!notices.empty()) notices.pop_front();
    if(!notice && viewer.delta) return viewer.delta->Encode(std::move(frame.data));
    return std::move(frame.data);
}

} // namespace tee
