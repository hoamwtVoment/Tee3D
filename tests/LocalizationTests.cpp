#include "Localization.h"
#include "SystemNotice.h"
#include "Simulation.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>

#define CHECK(condition) do { if(!(condition)) { \
    std::fprintf(stderr,"LocalizationTests line %d: %s\n",__LINE__,#condition); std::exit(1); \
} } while(false)

int main(int argc,char **argv)
{
    using namespace tee::i18n;
    namespace fs=std::filesystem;
    CHECK(argc==2 && Load(argv[1]));
    CHECK(!IsEnglish() && Tr("服务器列表")=="服务器列表");
    English(true);
    CHECK(Tr("服务器列表")=="Servers" && Tr("未收录")=="未收录");
    CHECK(Format("找到 {0} 个房间",{"17"})=="Rooms found: 17");
    CHECK(Format("踢出玩家：{0}",{"本地游戏"})=="Kick player: 本地游戏");
    CHECK(Format("踢出玩家：{0}",{"{0}"})=="Kick player: {0}");

    using tee::SystemNotice;
    SystemNotice event{SystemNotice::Rename,1,"本地游戏",0,"{1}"};
    const auto rename=SystemNotice::Decode(event.Encode());
    CHECK(rename && rename->Render(Format)=="本地游戏 #1 changed their name to {1}.");
    CHECK(rename->Render()=="「本地游戏」 #1 改名为「{1}」");
    event.kind=SystemNotice::VoteEnd;
    event.proposal=tee::Proposal::Spectate;
    event.target=2;
    event.outcome=tee::VoteOutcome::Rejected;
    event.yes=2;
    event.no=3;
    const auto vote=SystemNotice::Decode(event.Encode());
    CHECK(vote && vote->Render(Format)=="Vote failed: Move to spectators: {1} #2 (2 yes, 3 no)");
    CHECK(!SystemNotice::Decode(event.Encode()+" x"));
    CHECK(!SystemNotice::Decode("sys1 0 1 fe 0 - 0 0 0 0 0"));
    CHECK(!SystemNotice::Decode("sys1 0 1 - 0 - 0 0 0 5 4"));
    CHECK(!SystemNotice::Decode("sys1 0 1 - 0 - 0 0 0 0 0 extra"));
    CHECK(!SystemNotice::Decode("sys1 0 1 - 0 - 1 0 0 0 0"));
    CHECK(!SystemNotice::Decode("sys1 0 1 - 0 - 0 0 0 0"));
    CHECK(!SystemNotice::Decode("sys1 0 1 610a62 0 - 0 0 0 0 0"));
    CHECK(Format("聊天  {0}：{1}",{"玩家","本地游戏"})=="Chat  玩家: 本地游戏");
    CHECK(Format("地图校验不一致：{0}",{"Courtyard"})=="Map checksum mismatch: Courtyard");
    tee::Simulation game;
    using Feedback=tee::Simulation::Feedback;
    game.SetMessage(Feedback::Refill,tee::Grenade);
    CHECK(HudMessage(game)=="Grenade launcher · Ammo refilled");
    English(false);
    CHECK(HudMessage(game)=="榴弹发射器 · 弹药补满");
    game.SetMessage(Feedback::Armor,3);
    CHECK(HudMessage(game)=="护甲 +3");
    English(true);
    CHECK(HudMessage(game)=="Armor +3");
    game.SetMessage(Feedback::Empty);
    CHECK(HudMessage(game)=="Out of ammo");
    game.SetMessage("本地游戏");
    CHECK(HudMessage(game)=="本地游戏");

    const auto file=fs::temp_directory_path()/("tee3d-language-"+
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".txt");
    CHECK(!Load(file));
    for(auto text:{"missing tab","key\t","a\tb\na\tc","{0}\t{1}","{0}{0}\t{0}","a\tb\tc"}) {
        std::ofstream(file,std::ios::binary)<<text;
        CHECK(!Load(file) && Tr("服务器列表")=="Servers");
    }
    std::ofstream(file,std::ios::binary)<<"# comment\r\n{0} {1}\t{1} / {0}\r\n";
    CHECK(Load(file));
    CHECK(Format("{0} {1}",{"A","B"})=="B / A");
    CHECK(Tr("服务器列表")=="服务器列表");
    English(false);
    CHECK(Format("{0} {1}",{"A","B"})=="A B");
    CHECK(fs::remove(file));
}
