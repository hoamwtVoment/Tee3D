#include "Game.h"
#include "PlayerText.h"
#include <fstream>
#include <cstdio>
#include <cstdlib>

void ninslash::App::DrawScene(bool) {}
#define CHECK(condition) do { if(!(condition)) { \
    std::fprintf(stderr,"ProfileTests line %d: %s\n",__LINE__,#condition); std::exit(1); \
} } while(false)

using namespace ninslash;
int main()
{
    namespace fs=std::filesystem;
    using namespace playertext;
    const auto root=fs::temp_directory_path()/("Tee3D-Profile-"+std::to_string(GetCurrentProcessId()));
    CHECK(fs::create_directory(root));
    CHECK(SetEnvironmentVariableW(L"LOCALAPPDATA",root.c_str()));
    CHECK(SetEnvironmentVariableW(L"APPDATA",root.c_str()));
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
    Outfit mixed=Outfit::Robo();
    mixed.rgb[Head]=0x123456;
    mixed.part[Mask]=4;
    a.ApplyOutfit(mixed);
    a.botOutfits[1]=Outfit::Tee();
    a.SaveOutfits();
    a.r.width=1920;
    a.r.height=1080;
    a.inputFrame.keysPressed['I']=true;
    a.UpdateInput(.01f);
    CHECK(a.paused && a.menu.page==Menu::Backpack);
    auto click=[&](int x,int y) {
        a.inputFrame={};
        a.inputFrame.mousePressed[0]=true;
        a.inputFrame.cursorX=x;
        a.inputFrame.cursorY=y;
        a.UpdateInput(.01f);
    };
    click(1032,526); // arc
    click(1550,658); // capacitor
    click(1490,951);
    CHECK(!a.paused && a.weapon==module::Recipe(2,5));
    a.EditPack(1,module::Recipe(7,1),false);
    a.EditPack(0,module::Recipe(7,1),false);
    CHECK(a.blueprints[1]==a.weapon && a.blueprints[0]==module::Recipe(7,1));
    App b;
    b.InitWorld();
    b.LoadSettings();
    CHECK(!b.profile.open && !b.paused && b.profile.name=="我的 昵称");
    CHECK(b.pack==a.blueprints && b.Owns(a.weapon));
    CHECK(b.outfit==mixed && b.custom==mixed);
    CHECK(b.BotOutfit(1)==Outfit::Tee() && b.BotOutfit(0)==Outfit::Robo());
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
    CHECK(fs::exists(clientCfg) && !fs::exists(root/"Tee3D/settings.txt"));
    std::ofstream(root/"Tee3D/settings.txt")<<"7 62 0.0032 0.7 0 1\nLegacy\n";
    std::ofstream(clientCfg)<<"player_name \"Shared Tee\"\nlanguage en\nsensitivity 2\n"
                             "mute 1\nvolume 0.25\nfov 80\nfps 0\nmaster_server 192.0.2.1:23000\n";
    b.LoadSettings();
    CHECK(b.profile.name=="Shared Tee" && b.english && b.muted && !b.showFps);
    CHECK(b.volume==.25f && b.r.fovDegrees==80 && b.sensitivity==.0064f && b.cameraDistance==7);
    b.volume=.5f;
    b.SaveSettings();
    a.LoadSettings();
    CHECK(a.english && a.volume==.5f && a.profile.name=="Shared Tee");
    CHECK(ServerAddress::Master()=="192.0.2.1:23000");
    fs::remove(clientCfg);
    fs::remove(root/"Tee3D/backpack.txt");
    fs::remove(root/"Tee3D/settings.txt");
    fs::remove(root/"Tee3D/outfits.txt");
    fs::remove(root/"Tee3D");
    fs::remove(root/"settings.cfg");
    fs::remove(cfg);
    fs::remove(root/"DDNet");
    fs::remove(root);
    std::puts("Profile checks passed");
}
