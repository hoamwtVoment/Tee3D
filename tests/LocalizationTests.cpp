#include "Localization.h"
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
