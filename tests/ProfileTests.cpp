#include "Game.h"
#ifndef _WIN32
#include <unistd.h>
#endif
#include "Localization.h"
#include "PlayerText.h"
#include <fstream>
#include <cstdio>
#include <cstdlib>

void tee::App::DrawScene(bool) {}
#define CHECK(condition) do { if(!(condition)) { \
    std::fprintf(stderr,"ProfileTests line %d: %s\n",__LINE__,#condition); std::exit(1); \
} } while(false)

using namespace tee;
int main()
{
    namespace fs=std::filesystem;
    using namespace playertext;
#ifdef _WIN32
    const auto pid=GetCurrentProcessId();
#else
    const auto pid=getpid();
#endif
    const auto root=fs::temp_directory_path()/("Tee3D-Profile-"+std::to_string(pid));
    CHECK(fs::create_directory(root));
#ifdef _WIN32
    CHECK(SetEnvironmentVariableW(L"LOCALAPPDATA",root.c_str()));
    CHECK(SetEnvironmentVariableW(L"APPDATA",root.c_str()));
#else
    CHECK(setenv("XDG_CONFIG_HOME",root.c_str(),1)==0);
    CHECK(setenv("XDG_DATA_HOME",root.c_str(),1)==0);
    CHECK(setenv("HOME",root.c_str(),1)==0);
#endif
    CHECK(Name("  小明  A  ")=="小明  A");
    CHECK(Name("　 \u200b").empty() && Name("bad\nname").empty());
    CHECK(Decode("ff",48).empty() && Decode("e1",48).empty() && Decode("c080",48).empty());
    CHECK(Decode(Encode("Test 中文"),48)=="Test 中文");
    CHECK(Name("0123456789abcdefg")=="0123456789abcdef");
    CHECK(Letters(Name("零一二三四五六七八九零一二三四五六七八九"))==16);
    fs::create_directories(root/"DDNet");
    auto cfg=root/"DDNet/settings_ddnet.cfg";
    std::ofstream(cfg)<<"\xef\xbb\xbfplayer_name \"旧昵称\"\n"
                      <<"dummy_name \"not mine\"\nbind t something\n"
                      <<"player_name \"小明 \\\"A\\\"\"\nplayer_name_other \"ignore\"\n";
    CHECK(Profile::ReadConfig(cfg)=="小明 \"A\"");
    std::ofstream(root/"settings.cfg")<<"player_name Tee\n";
    CHECK(Profile::ReadConfig(root/"settings.cfg")=="Tee");
    App a;
    a.InitWorld();
    a.LoadSettings();
    CHECK(a.paused && a.profile.open);
    a.inputFrame.keysPressed[VK_RETURN]=true;
    a.UpdateInput(.01f);
    CHECK(a.profile.open && a.paused);
    a.inputFrame={};
    a.inputFrame.text="  我的 昵称 ";
    a.inputFrame.keysPressed[VK_RETURN]=true;
    a.UpdateInput(.01f);
    CHECK(!a.profile.open && !a.paused && a.profile.name=="我的 昵称");
    App b;
    b.InitWorld();
    b.LoadSettings();
    CHECK(!b.profile.open && !b.paused && b.profile.name=="我的 昵称");
    b.SetPaused(true);
    b.profile.Edit();
    b.inputFrame.text="另一个名字";
    b.inputFrame.keysPressed[VK_RETURN]=true;
    b.UpdateInput(.01f);
    CHECK(!b.profile.open && b.paused && b.profile.name=="另一个名字");
    b.ReceiveNames("1:"+Encode("远方") + " 2:"+Encode("Player B"));
    CHECK(b.PeerName(1)=="远方" && b.PeerName(2)=="Player B");
    b.ReceiveNames("2:"+Encode("新玩家"));
    CHECK(b.PeerName(1)=="玩家 #1" && b.PeerName(2)=="新玩家");
    const auto clientCfg=root/"Tee3D/client.cfg";
    CHECK(fs::exists(clientCfg));
    std::ofstream(root/"Tee3D/settings.txt")<<"7 62 0.0032 0.7 0 1\nLegacy\n";
    std::ofstream(clientCfg)<<"# Client settings\nplayer_name \"测试 名字\"\nzoom 20\nfov 82\n"
        <<"volume 0.45\nmute 1\nfps 0\nsensitivity 2\nmaster_server localhost:23123\nlanguage en\n";
    b.LoadSettings();
    CHECK(i18n::IsEnglish());
    CHECK(b.cameraDistance==7 && b.r.fovDegrees==82 && b.profile.name=="测试 名字");
    CHECK(b.muted && !b.showFps && b.sensitivity==.0064f && b.volume==.45f);
    b.SaveSettings();
    i18n::English(false);
    fs::remove(root/"Tee3D/settings.txt");
    a.LoadSettings();
    CHECK(i18n::IsEnglish());
    CHECK(a.profile.name=="测试 名字" && a.cameraDistance==7 && a.muted && !a.showFps);
    CHECK(a.sensitivity==.0064f && a.r.fovDegrees==82 && a.volume==.45f);
    CHECK(ServerAddress::Master()=="localhost:23123");
    std::ofstream(clientCfg)<<"language unknown\n";
    a.LoadSettings();
    CHECK(!i18n::IsEnglish());
    fs::remove(clientCfg);
    fs::remove(root/"Tee3D");
    fs::remove(root/"settings.cfg");
    fs::remove(cfg);
    fs::remove(root/"DDNet");
    fs::remove(root);
    std::puts("Profile checks passed");
}
