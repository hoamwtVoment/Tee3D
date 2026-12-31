#include "../server/Controller.h"
#include "Protocol.h"
#include "PlayerText.h"
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace {
using namespace ninslash;

#define CHECK(condition) do { if(!(condition)) { \
    std::fprintf(stderr,"ControllerTests line %d: %s\n",__LINE__,#condition); std::exit(1); \
} } while(false)

constexpr std::string_view Idle="i 0 0 0 -1 0 0 6.75";
bool Verify(std::string_view p) { return p=="unit-test"; }

struct State {
    int map{},type{},target{},yes{},no{},total{},choice{};
    uint32_t ack{};
    float remaining{};
    std::string notice;
    Simulation game;
};

State Read(Controller &c,int id)
{
    State state;
    const auto data=c.Frame(id);
    const auto end=data.find('\n');
    CHECK(end!=data.npos && data.size()<=65536);
    std::istringstream header(data.substr(0,end));
    CHECK(header>>state.map>>state.type>>state.target>>state.remaining>>
          state.yes>>state.no>>state.total>>state.choice);
    CHECK(header.get()==' ');
    std::getline(header,state.notice);
    wire::Reader reader{std::string_view(data).substr(end+1)};
    wire::Transfer(reader,state.game);
    if(!reader.data.empty()) wire::PredictionState(reader,state.game,state.ack);
    if(!reader.data.empty()) wire::SocialState(reader,state.game);
    CHECK(reader.data.empty());
    return state;
}

void Outfits()
{
    Controller room(Verify);
    int a=room.Join(),b=room.Join(),legacy=room.Join();
    Outfit mixed=Outfit::Robo();
    mixed.part[Topper]=14;
    mixed.rgb[Feet]=0x010203;
    const auto data=mixed.Encode();
    Outfit check;
    CHECK(Outfit::Decode(data,check) && check==mixed);
    CHECK(!Outfit::Decode(data+"0",check));
    CHECK(!Outfit::Decode("0ff"+data.substr(3),check));
    room.Command(a,"i skin1 "+data);
    room.Command(b,"i skin1 "+Outfit::Tee().Encode());
    const auto roster="skins 1:"+data+" 2:"+Outfit::Tee().Encode();
    CHECK(Read(room,a).notice==roster && Read(room,b).notice==roster);
    CHECK(Read(room,legacy).notice.empty());
    room.Command(b,"i skin1 bad");
    CHECK(Read(room,a).notice.empty());
    room.Leave(b);
    CHECK(room.Join()==b);
    CHECK(Read(room,a).notice=="skins 1:"+data);
}

void Advance(Controller &c,int ticks)
{
    for(int i=0;i<ticks;++i) {
        if(i%40==0)
            for(int id=1;id<=Room::MaxUsers;++id)
                if(!c.Kicked(id)) c.Command(id,Idle);
        c.Tick();
    }
}

void Names()
{
    Controller c(Verify);
    CHECK(c.Join()==1 && c.Join()==2);
    c.Command(1,"name 0a");
    CHECK(Read(c,1).notice.empty());
    const auto nick=playertext::Encode("小明 1");
    c.Command(1,"name "+nick);
    CHECK(Read(c,1).notice=="names 1:"+nick);
    CHECK(Read(c,2).notice.empty()); // Legacy viewer.
    c.Command(2,"name 42");
    CHECK(Read(c,1).notice=="names 1:"+nick+" 2:42");
    CHECK(Read(c,2).notice=="names 1:"+nick+" 2:42");
    c.Leave(1);
    CHECK(Read(c,2).notice=="names 2:42");
}

void Privileges()
{
    int calls=0;
    Controller c([&](std::string_view p){ ++calls; return Verify(p); });
    CHECK(c.Join()==1 && c.Join()==2);
    for(auto line:{"give all","kick 2","force_vote yes","map baseplate","reset","respawn","mute_chat 2","unmute_chat 2","tune gravity 0","tune_reset"}) {
        c.Command(1,line);
        CHECK(Read(c,1).notice.starts_with("Admin only."));
    }
    CHECK(!c.Kicked(2) && Read(c,1).map==1 && Read(c,1).game.armor==0);
    c.Command(1,"rcon_auth wrong");
    CHECK(Read(c,1).notice=="RCON rejected.");
    c.Command(1,"rcon_auth unit-test");
    CHECK(Read(c,1).notice.starts_with("Please wait") && calls==1);
    Advance(c,100);
    c.Command(1,"rcon_auth unit-test");
    CHECK(Read(c,1).notice=="RCON authenticated." && calls==2);
    c.Command(1,"give all");
    CHECK(Read(c,1).game.armor==10 && Read(c,2).game.armor==0);
    c.Command(2,"kick 1");
    CHECK(!c.Kicked(1));
    c.Command(1,"kick 101");
    CHECK(Read(c,1).game.bots[0].kicked);
    c.Command(1,"map 314159");
    CHECK(Read(c,2).map==314159);
    c.Command(1,"map 31415x");
    CHECK(Read(c,2).map==314159);
    c.Command(1,"map baseplate");
    CHECK(Read(c,1).map==0 && Read(c,2).game.bots[0].kicked);
    c.Command(1,"reset");
    CHECK(!Read(c,1).game.bots[0].kicked);
    c.Command(1,"kick 2");
    CHECK(c.Kicked(2) && c.Frame(2).empty());
    CHECK(c.Join()==3); // Do not recycle a slot until Leave.
    c.Leave(2);
    CHECK(c.Join()==2);
    c.Command(1,"rcon_logout");
    c.Command(1,"kick 2");
    CHECK(!c.Kicked(2));
    c.Leave(1);
    CHECK(c.Join()==1);
    c.Command(1,"kick 2");
    CHECK(!c.Kicked(2) && Read(c,1).notice.starts_with("Admin only."));
}

void MapSeedVote()
{
    Controller c(Verify);
    for(int i=1;i<=8;i++) CHECK(c.Join()==i);
    for(int i=1;i<=8;i++) c.Command(i,"i arsenal1");
    c.Command(1,"propose 0 1000000");
    CHECK(!Read(c,1).total);
    c.Command(1,"propose 0 764159");
    CHECK(Read(c,2).target==764159);
    for(int i=1;i<=5;i++) c.Command(i,"vote 1");
    Simulation expected;
    expected.InitWorld(ArenaId(764159));
    for(int i=1;i<=8;i++) {
        const auto state=Read(c,i);
        CHECK(state.map==764159 && state.game.pickups.size()==expected.pickups.size());
        CHECK(Len(state.game.player-expected.arena.landings[i-1])<.01f);
    }
}

void Ballots()
{
    Controller c(Verify);
    CHECK(c.Join()==1 && c.Join()==2);
    for(auto bad:{"propose 0 1","propose 1 -1","propose 1 -9","propose 1 -2147483648",
                   "propose 2 4","propose 1 5x","propose 9 1"}) {
        c.Command(1,bad);
        CHECK(Read(c,1).total==0);
    }
    c.Command(1,"propose 0 0");
    CHECK(c.Join()==3);
    const auto late=Read(c,3);
    CHECK(late.total==2 && late.choice==2 && late.remaining==15);
    c.Command(3,"vote 1");
    c.Command(1,"vote 1");
    c.Command(1,"vote -1");
    c.Command(1,"force_vote yes");
    const auto pending=Read(c,1);
    CHECK(pending.yes==1 && !pending.no && pending.choice==1 && pending.map==1);
    c.Command(2,"vote 1");
    CHECK(Read(c,3).map==0 && Read(c,2).notice=="Vote passed.");
    c.Command(1,"propose 1 3");
    CHECK(!Read(c,1).total); // Per-initiator cooldown.
    c.Command(2,"propose 2 -3");
    c.Command(1,"vote 1");
    c.Command(2,"vote 1");
    CHECK(Read(c,3).game.spectator);
    c.Command(3,"observe 0");
    CHECK(Read(c,3).game.spectator);
    Advance(c,500);
    c.Command(3,"observe 0");
    CHECK(!Read(c,3).game.spectator);
    c.Command(2,"propose 1 0");
    c.Command(1,"vote -1");
    c.Command(2,"vote -1");
    CHECK(!Read(c,1).game.bots[0].kicked && !Read(c,1).total);
    c.Command(3,"propose 1 -1");
    c.Leave(1);
    CHECK(Read(c,3).total==0);
    CHECK(c.Join()==1);
    c.Command(1,"propose 2 2");
    Advance(c,750);
    CHECK(!Read(c,2).total && !Read(c,2).game.bots[2].spectator);
    c.Command(2,"rcon_auth unit-test");
    c.Command(1,"propose 1 -3");
    c.Command(2,"force_vote no");
    CHECK(!Read(c,2).total && !c.Kicked(3));
    c.Command(3,"propose 2 2");
    c.Command(2,"force_vote yes");
    CHECK(Read(c,1).game.bots[2].spectator);
}

void ChatBroadcast()
{
    Controller c(Verify);
    CHECK(c.Join()==1 && c.Join()==2);
    for(auto bad:{"chat","chat 4","chat Z0","chat 41 42","chat 00","chat 0a","chat 0D",
                  "chat 7F","chat C280","chat E280A8","chat C080","chat e4bd","chat 80",
                  "chat E08080","chat EDA080","chat F4908080","chat F5808080"}) {
        c.Command(1,bad);
        CHECK(Read(c,2).notice.empty());
    }
    c.Command(1,"chat "+std::string(242,'4'));
    c.Command(1,"chat e4bda0e5a5bd");
    CHECK(Read(c,1).notice=="chat 1 e4bda0e5a5bd");
    CHECK(Read(c,2).notice=="chat 1 e4bda0e5a5bd");
    c.Command(2,"chat F09F9880");
    CHECK(Read(c,1).notice=="chat 2 F09F9880");
    Advance(c,34);
    c.Command(1,"chat 41");
    CHECK(Read(c,1).notice.empty());
    c.Tick();
    c.Command(1,"chat "+std::string(240,'4'));
    const auto frame=c.Frame(1);
    CHECK(frame.find('\n')<300 && frame.find("chat 1 "+std::string(240,'4'))!=frame.npos);
}

void Social()
{
    Controller c(Verify);
    CHECK(c.Join()==1 && c.Join()==2);
    c.Command(1,"i social1");
    c.Command(1,"name 41");
    CHECK(Read(c,1).notice=="system 「A」 #1 加入了游戏");
    c.Command(2,"i social1");
    c.Command(2,"name "+playertext::Encode("小明"));
    for(int id:{1,2}) CHECK(Read(c,id).notice=="system 「小明」 #2 加入了游戏");
    c.Command(2,"name 42");
    for(int id:{1,2}) CHECK(Read(c,id).notice=="names 1:41 2:42");
    c.Command(1,"rcon_auth unit-test");
    CHECK(Read(c,1).notice=="RCON authenticated.");
    for(auto bad:{"mute_chat 1","mute_chat 9","mute_chat 2 0","mute_chat 2 3601","unmute_chat 2 1"}) {
        c.Command(1,bad);
        CHECK(Read(c,1).notice.starts_with("Use mute_chat"));
    }
    c.Command(1,"mute_chat 2 1");
    for(int id:{1,2}) CHECK(Read(c,id).notice=="system 「B」 #2 被禁言 1 秒");
    c.Command(2,"chat 41");
    CHECK(Read(c,2).notice=="system 你已被禁言，还剩 1 秒");
    Advance(c,49);
    CHECK(Read(c,1).notice.empty());
    c.Tick();
    for(int id:{1,2}) CHECK(Read(c,id).notice=="system 「B」 #2 已解除禁言");
    c.Command(2,"chat 41");
    for(int id:{1,2}) CHECK(Read(c,id).notice=="chat 2 41");
    c.Command(1,"mute_chat 2");
    c.Command(1,"unmute_chat 2");
    for(int id:{1,2}) {
        CHECK(Read(c,id).notice.ends_with("被禁言 60 秒"));
        CHECK(Read(c,id).notice.ends_with("已解除禁言"));
    }
    c.Command(1,"mute_chat 2");
    CHECK(Read(c,1).notice.ends_with("被禁言 60 秒"));
    c.Leave(2);
    CHECK(Read(c,1).notice=="system 「B」 #2 退出了游戏");
    CHECK(c.Join()==2);
    c.Command(2,"i social1");
    c.Command(2,"name 43");
    CHECK(Read(c,1).notice=="system 「C」 #2 加入了游戏");
    c.Command(2,"chat 41");
    CHECK(Read(c,1).notice=="chat 2 41");
    c.Command(1,"propose 1 -2");
    c.Command(1,"force_vote yes");
    CHECK(c.SendKickReason(2));
    c.Leave(2);
    CHECK(Read(c,1).notice=="system 「A」 #1 发起投票 · 踢出玩家：「C」 #2");
    CHECK(Read(c,1).notice.starts_with("system 管理员强制通过投票"));
    CHECK(Read(c,1).notice=="system 「C」 #2 被踢出了房间");
    CHECK(Read(c,1).notice=="names 1:41");
}

void SpectatorChat()
{
    Controller c(Verify);
    CHECK(c.Join()==1 && c.Join()==2);
    c.Command(1,"i social1");
    c.Command(2,"i social1");
    c.Command(1,"name "+playertext::Encode("小明"));
    c.Command(2,"name 42");
    for(int id:{1,2}) {
        CHECK(Read(c,id).notice.ends_with("加入了游戏"));
        CHECK(Read(c,id).notice.ends_with("加入了游戏"));
        CHECK(Read(c,id).notice.starts_with("names "));
    }
    c.Command(1,"observe 1");
    c.Command(1,"observe 1");
    for(int id:{1,2}) {
        const auto frame=Read(c,id);
        CHECK(frame.notice=="system 「小明」 #1 加入了旁观队伍");
        CHECK(id==1 ? frame.game.spectator : frame.game.bots.at(4).spectator);
        CHECK(Read(c,id).notice.empty());
    }
    c.Command(1,"observe 0");
    CHECK(Read(c,1).notice.starts_with("system 请在 "));
    CHECK(Read(c,2).notice.empty());
    Advance(c,25);
    c.Command(1,"observe 0");
    for(int id:{1,2}) CHECK(Read(c,id).notice=="system 「小明」 #1 重新加入了游戏");
    c.Command(2,"propose 2 -1");
    for(int id:{1,2}) CHECK(Read(c,id).notice=="system 「B」 #2 发起投票 · 移至旁观：「小明」 #1");
    c.Command(1,"vote 1");
    CHECK(Read(c,1).notice=="system 你投了赞成票");
    c.Command(2,"vote 1");
    for(int id:{1,2}) {
        CHECK(Read(c,id).notice=="system 投票通过 · 移至旁观：「小明」 #1（2 赞成，0 反对）");
        CHECK(Read(c,id).notice=="system 「小明」 #1 被投票移至旁观队伍");
    }
    c.Command(2,"rcon_auth unit-test");
    c.Command(2,"map baseplate");
    CHECK(Read(c,1).notice=="Map changed.");
    CHECK(Read(c,1).notice.empty() && Read(c,1).game.spectator);
}

void VoteChat()
{
    Controller c(Verify);
    CHECK(c.Join()==1 && c.Join()==2);
    c.Command(1,"name 41");
    c.Command(2,"name 42");
    for(int id:{1,2}) {
        c.Command(id,"i social1");
        CHECK(Read(c,id).notice.starts_with("names "));
    }
    c.Command(1,"propose 0 0");
    c.Command(2,"vote -1");
    for(int id:{1,2}) {
        CHECK(Read(c,id).notice=="system 「A」 #1 发起投票 · 更换地图：Baseplate");
        CHECK(Read(c,id).notice=="system 投票未通过 · 更换地图：Baseplate（0 赞成，1 反对）");
    }
    c.Command(2,"propose 1 0");
    Advance(c,750);
    for(int id:{1,2}) {
        CHECK(Read(c,id).notice.ends_with("踢出玩家：机器人 1"));
        CHECK(Read(c,id).notice.starts_with("system 投票超时"));
        CHECK(Read(c,id).notice.starts_with("names "));
    }
    c.Command(1,"rcon_auth unit-test");
    c.Command(1,"propose 0 0");
    c.Command(1,"force_vote no");
    CHECK(Read(c,2).notice.starts_with("system 「A」 #1 发起投票"));
    CHECK(Read(c,2).notice.starts_with("system 管理员强制否决投票"));
    c.Command(2,"propose 1 -1");
    c.Leave(1);
    CHECK(Read(c,2).notice.ends_with("踢出玩家：「A」 #1"));
    CHECK(Read(c,2).notice.ends_with("退出了游戏"));
    CHECK(Read(c,2).notice.starts_with("system 投票已取消"));
}

void RemoteJumps()
{
    Controller c(Verify);
    CHECK(c.Join()==1 && c.Join()==2 && c.Join()==3);
    c.Command(1,"i social1");
    c.Command(1,"i 0 0 0 -1 0 0 6.75 1");
    c.Command(3,"i 0 0 0 -1 0 0 6.75 1");
    c.Command(2,"i 64 0 0 -1 0 0 6.75 1");
    c.Tick();
    CHECK(!Read(c,2).game.grounded && Read(c,1).game.bots.at(5).doubleJump);
    c.Command(2,"i 64 0 0 -1 0 0 6.75 2");
    c.Tick();
    CHECK(!Read(c,2).game.doubleJump && !Read(c,1).game.bots.at(5).doubleJump);
    CHECK(Read(c,3).game.bots.at(5).doubleJump); // Legacy viewer: no extra trailer.
    Advance(c,90);
    CHECK(Read(c,2).game.grounded && Read(c,1).game.bots.at(5).doubleJump);
}

void RoomTuning()
{
    Controller c(Verify);
    CHECK(c.Join()==1 && c.Join()==2);
    for(int id:{1,2}) {
        c.Command(id,"i social1");
        c.Command(id,"i 0 0 0 -1 0 0 6.75 1");
    }
    c.Tick();
    c.Command(1,"rcon_auth unit-test");
    CHECK(Read(c,1).notice=="RCON authenticated.");
    for(auto bad:{"tune gravity nan","tune gravity -1","tune hook_length 9e99","tune player_hooking 0.2",
                  "tune not_a_rule 1","tune gravity","tune_reset 0"}) {
        c.Command(1,bad);
        CHECK(!Read(c,1).notice.empty());
        CHECK(Read(c,2).game.rules==tuning::Rules{});
    }
    c.Command(1,"tune gravity 0");
    c.Command(1,"tune ground_jump_impulse 8");
    c.Command(1,"tune shotgun_hitscan 0");
    c.Command(1,"i 2048 0 0 -1 0 0 6.75 2");
    c.Command(2,"i 64 0 0 -1 0 0 6.75 2");
    c.Tick();
    const auto peer=Read(c,2).game;
    CHECK(peer.bots.at(4).typing && peer.rules.gravity==0 && peer.rules.shotgunHitscan==0);
    CHECK(std::abs(peer.velocity.y-8*tuning::SpeedUnit)<.001f);
    c.Command(1,"map baseplate");
    c.Tick();
    CHECK(!Read(c,2).game.bots.at(4).typing && Read(c,2).game.rules==peer.rules);
    c.Command(1,"tune_reset");
    CHECK(Read(c,2).game.rules==tuning::Rules{});
    c.Command(1,"give all");
    c.Command(1,"i 512 3 0 -1 0 0 6.75 3");
    c.Tick();
    CHECK(Read(c,2).game.tracers.size()==5);
    Advance(c,7);
    CHECK(Read(c,2).game.tracers.empty());
    c.Command(1,"tune gravity 0.2");
    c.Leave(1);
    c.Leave(2);
    CHECK(c.Join()==1);
    c.Command(1,"i social1");
    c.Command(1,"i 0 0 0 -1 0 0 6.75 1");
    c.Tick();
    CHECK(Read(c,1).game.rules==tuning::Rules{});
}

void DeltaFrames()
{
    wire::SnapshotDelta encoder,decoder;
    Controller generated(Verify);
    CHECK(generated.Join(ArenaId(987654))==1);
    auto seedFrame=generated.Frame(1);
    CHECK(seedFrame.starts_with("987654 ") && decoder.Decode(seedFrame));
    std::string full(65536,'0');
    for(int n=0;n<32;++n) {
        for(int i=1+n;i<65536;i+=100+n) full[i]=char(n);
        full[65535]=char(n);
        full.replace(44,630,630,char(255-n));
        auto packet=encoder.Encode(full);
        CHECK(packet.size()<=full.size());
        CHECK(decoder.Decode(packet) && packet==full);
    }
    for(auto invalid:{std::string("\xd1xx"),std::string("\xd1xxx")}) {
        wire::SnapshotDelta empty;
        CHECK(!empty.Decode(invalid));
    }
    Controller c(Verify);
    CHECK(c.Join()==1 && c.Join()==2);
    c.Command(1,"i delta1");
    wire::SnapshotDelta state;
    auto first=c.Frame(1);
    CHECK(first.front()=='1' && state.Decode(first));
    c.Tick();
    auto patch=c.Frame(1);
    CHECK(patch.size()<first.size()/4 && state.Decode(patch) && first!=patch);
    CHECK(c.Frame(2).front()=='1');
    c.Leave(1);
    CHECK(c.Join()==1 && c.Frame(1).front()=='1');
}

void PredictionAck()
{
    Controller c(Verify);
    CHECK(c.Join()==1 && c.Join()==2);
    const auto start=Read(c,1);
    CHECK(!start.ack);
    c.Command(1,"i 8 5 0 -1 0 0 6.75 1");
    CHECK(!Read(c,1).ack); // Received, but not yet simulated.
    c.Tick();
    const auto moved=Read(c,1);
    CHECK(moved.ack==1 && moved.game.player.x>start.game.player.x);
    CHECK(moved.game.weapon==Hammer && !moved.game.Owns(Rifle));
    CHECK(!Read(c,2).ack); // Legacy peers get unchanged snapshots.

    c.Command(1,"i 320 0 0 -1 0 0 6.75 2");
    c.Command(1,"i 0 0 0 -1 1 0 6.75 2"); // Duplicate.
    c.Command(1,"i 0 0 0 -1 1 0 6.75 1"); // Stale.
    c.Command(1,"i 0 0 0 -1 4 0 6.75 3"); // Invalid yaw.
    CHECK(Read(c,1).ack==1);
    c.Tick();
    const auto jumped=Read(c,1);
    CHECK(jumped.ack==2 && jumped.game.yaw==0 && !jumped.game.grounded);
    CHECK(jumped.game.hook.Visible() && jumped.game.hook.travel>0);
    CHECK(jumped.game.hook.direction.z<-.9f);
    c.Command(1,"i 0 0 0 -1 0 0 6.75 3");
    c.Command(1,"i 0 0 0 -1 0 0 6.75 4");
    c.Tick();
    CHECK(Read(c,1).ack==4);
}

void ModuleNegotiation()
{
    Controller c(Verify);
    CHECK(c.Join()==1 && c.Join()==2 && c.Join()==3);
    const module::Pack slots{module::Recipe(3,0),module::Recipe(7,5)};
    c.Command(1,"i kit1 "+module::Encode(slots)+" 1");
    c.Command(2,"i arsenal1");
    c.Command(3,"i kit1 000000000000 0");
    c.Command(1,"i 512 0 0 -1 0 0 6.75");
    c.Tick();
    const auto current=Read(c,1);
    CHECK(current.game.pack==slots && current.game.weapon==slots[0]);
    CHECK(current.game.ammo[slots[0]]==MaxAmmo(slots[0])-1);
    CHECK(Read(c,2).game.bots[4].weapon==Gun);
    CHECK(Read(c,3).game.bots[4].weapon==slots[0]);
    for(auto invalid:{"202000000000","990000000000","010000000000","aaaaaaaaaaaa","123"})
        c.Command(1,"i kit1 "+std::string(invalid)+" 1");
    CHECK(Read(c,1).game.pack==slots);
    c.Command(1,"i 0 74 0 -1 0 0 6.75");
    c.Tick();
    CHECK(Read(c,1).game.weapon==slots[1]);
    c.Command(1,"i kit1 000000000000 0");
    CHECK(Read(c,1).game.weapon==Hammer);
}

void WeaponNegotiation()
{
    Controller c(Verify);
    CHECK(c.Join()==1 && c.Join()==2);
    c.Command(1,"i arsenal1");
    c.Command(1,"rcon_auth unit-test");
    c.Command(1,"give all");
    c.Command(1,"i 512 7 0 -1 0 0 6.75");
    c.Tick();
    const auto expanded=Read(c,1),legacy=Read(c,2);
    CHECK(expanded.game.arsenal && expanded.game.weapon==Bazooka && expanded.game.ammo[Bazooka]==9);
    CHECK(!legacy.game.arsenal && !legacy.game.Owns(Bazooka));
    CHECK(legacy.game.bots[4].weapon==Gun);
    CHECK(expanded.game.pickups.size()==legacy.game.pickups.size()+WeaponCount-ArcPistol);
    c.Command(1,"i 0 20 0 -1 0 0 6.75");
    c.Tick();
    CHECK(Read(c,1).game.weapon==Claw);
}

void ControlsAndLimits()
{
    Controller c(Verify);
    for(int id=1;id<=Room::MaxUsers;++id) CHECK(c.Join()==id);
    CHECK(c.Join()==0);
    c.Command(1,"i 576 2 1 5 1.25 -0.2 6.75");
    c.Command(1,"i 0 0 1 -1 1.25 -0.2 6.75");
    c.Command(1,"i 0 5 1 -1 nan 0 6.75");
    c.Command(1,"i 0 5 1 -1 4 0 6.75");
    c.Command(1,"i 4096 5 1 -1 0 0 6.75");
    c.Tick();
    const auto s=Read(c,1);
    CHECK(s.game.yaw==1.25f && s.game.weapon==Gun && s.game.ammo[Gun]==9);
    CHECK(!s.game.grounded && s.game.doubleJump);
    CHECK(Read(c,2).game.bots[4].emote==5);
    c.Tick();
    CHECK(Read(c,1).game.doubleJump);
    for(int i=0;i<160;++i) c.Command(8,Idle);
    CHECK(!c.Kicked(8));
    c.Command(8,Idle);
    CHECK(c.Kicked(8));
    c.Command(7,"observe 1\ngive all");
    CHECK(c.Kicked(7));
    c.Command(6,std::string(513,'X'));
    CHECK(c.Kicked(6));
    for(int i=0;i<401;++i) c.Tick();
    CHECK(c.Kicked(1) && c.Kicked(5));
    for(int id=1;id<=Room::MaxUsers;++id) c.Leave(id);
    CHECK(c.Join()==1 && Read(c,1).map==1 && Read(c,1).game.time==0);
}
} // namespace

int main()
{
    Outfits();
    Privileges();
    Names();
    MapSeedVote();
    Ballots();
    ChatBroadcast();
    Social();
    SpectatorChat();
    VoteChat();
    RemoteJumps();
    RoomTuning();
    PredictionAck();
    DeltaFrames();
    ModuleNegotiation();
    WeaponNegotiation();
    ControlsAndLimits();
    std::puts("Room controller checks passed");
}
