#include "Game.h"
#include "Localization.h"
#include "PlayerText.h"
#include "TextEntry.h"
#include "Version.h"

#ifdef _WIN32
#include <commdlg.h>
#else
#include <cstdlib>
#include <cstdio>
#endif
#include <fstream>
#include <sstream>

namespace tee {
namespace {
namespace fs=std::filesystem;

std::string Discover(bool ddnet)
{
#ifdef _WIN32
    wchar_t root[MAX_PATH]{};
    DWORD n=GetEnvironmentVariableW(L"APPDATA",root,MAX_PATH);
    if(!n || n>=MAX_PATH) return {};
    const fs::path appdata(root);
#else
    std::vector<fs::path> roots;
    if(const auto *data=std::getenv("XDG_DATA_HOME");data && fs::path(data).is_absolute())
        roots.emplace_back(data);
    if(const auto *home=std::getenv("HOME");home && fs::path(home).is_absolute()) {
        roots.emplace_back(fs::path(home)/".local/share");
        roots.emplace_back(home);
    }
    for(const auto &root:roots) {
        for(const auto *dir:{"ddnet","teeworlds",".teeworlds"}) {
            for(const auto *file:{"settings_ddnet.cfg","settings.cfg","settings07.cfg","settings_07.cfg"}) {
                if(ddnet!=(std::string_view(file)=="settings_ddnet.cfg")) continue;
                auto name=Profile::ReadConfig(root/dir/file);
                if(!name.empty()) return name;
            }
        }
    }
    return {};
#endif
#ifdef _WIN32
    if(ddnet) {
        for(auto dir:{L"DDNet",L"Teeworlds"}) {
            auto name=Profile::ReadConfig(appdata/dir/L"settings_ddnet.cfg");
            if(!name.empty()) return name;
        }
    } else {
        for(auto cfg:{L"settings.cfg",L"settings07.cfg",L"settings_07.cfg"}) {
            auto name=Profile::ReadConfig(appdata/L"Teeworlds"/cfg);
            if(!name.empty()) return name;
        }
    }
    return {};
#endif
}

fs::path Browse(NativeWindow owner)
{
#ifdef _WIN32
    auto label=[](std::string_view source) {
        const auto text=i18n::Tr(source);
        std::wstring wide(text.size(),L'\0');
        wide.resize(MultiByteToWideChar(CP_UTF8,0,text.data(),int(text.size()),wide.data(),int(wide.size())));
        return wide;
    };
    const auto title=label("选择 DDNet 或 Teeworlds 配置");
    auto filter=label("配置文件 (*.cfg)");
    filter.append(L"\0*.cfg\0",7); // c_str() supplies the second terminating NUL.
    wchar_t file[4096]{};
    OPENFILENAMEW dialog{};
    dialog.lStructSize=sizeof(dialog);
    dialog.hwndOwner=owner;
    dialog.lpstrFile=file;
    dialog.nMaxFile=DWORD(std::size(file));
    dialog.lpstrTitle=title.c_str();
    dialog.lpstrFilter=filter.c_str();
    dialog.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT;
    if(!GetOpenFileNameW(&dialog)) return {};
    return fs::path(file);
#else
    if(!owner) return {};
    // No paths or player-controlled values are interpolated into the command.
    FILE *dialog=popen("zenity --file-selection --file-filter='*.cfg'","r");
    if(!dialog) return {};
    char path[4096]{};
    const bool selected=fgets(path,sizeof(path),dialog)!=nullptr;
    if(pclose(dialog)!=0 || !selected) return {};
    const auto length=std::strlen(path);
    if(!length || path[length-1]!='\n') return {};
    path[length-1]=0;
    return fs::path(path);
#endif
}
}

// Parse a single known setting. Never run config commands, aliases or binds.
std::string Profile::ReadConfig(const std::filesystem::path &file)
{
    std::ifstream input(file,std::ios::binary);
    if(!input) return {};
    std::string result;
    char buffer[8192];
    while(input.getline(buffer,sizeof(buffer))) {
        std::string_view line(buffer);
        if(line.starts_with("\xef\xbb\xbf")) line.remove_prefix(3);
        const auto start=line.find_first_not_of(" \t");
        if(start==line.npos) continue;
        line.remove_prefix(start);
        if(!line.starts_with("player_name")) continue;
        line.remove_prefix(11);
        if(line.empty() || (line.front()!=' ' && line.front()!='\t')) continue;
        const auto value=line.find_first_not_of(" \t");
        if(value==line.npos) continue;
        line.remove_prefix(value);
        std::string raw;
        if(line.front()=='"') {
            line.remove_prefix(1);
            while(!line.empty() && line.front()!='"') {
                if(line.front()=='\\' && line.size()>1 && (line[1]=='"' || line[1]=='\\'))
                    line.remove_prefix(1);
                raw+=line.front();
                line.remove_prefix(1);
            }
            if(line.empty()) continue;
        } else raw=line.substr(0,line.find_first_of(" \r\t;#"));
        result=playertext::Name(raw);
    }
    return result;
}

void Profile::Edit()
{
    open=true;
    draft=name;
    selected=!draft.empty();
    hint.clear();
}

void Profile::Update(App &app)
{
    const auto &f=app.inputFrame;
    const auto &keys=f.keysPressed;
    if(keys[VK_ESCAPE] && !name.empty()) { open=false; return; }
    if(f.keysDown[VK_CONTROL] && keys['A']) selected=true;
    if(!f.text.empty() || keys[VK_BACK] || keys[VK_DELETE] || (f.keysDown[VK_CONTROL] && keys['V'])) {
        if(selected) draft.clear();
        selected=false;
        hint.clear();
        EditLine(app.hwnd,f,draft);
        while(playertext::Letters(draft)>playertext::MaxLetters || draft.size()>playertext::MaxBytes) {
            size_t i=draft.size()-1;
            while(i && (draft[i]&0xc0)==0x80) --i;
            draft.resize(i);
        }
    }
    if(f.mousePressed[0] || keys[VK_RETURN]) Panel(app,false);
}

void Profile::Draw(App &app) { Panel(app,true); }

void Profile::Panel(App &app,bool draw)
{
    auto &r=app.r;
    constexpr float bg[]={.085f,.135f,.19f,.97f}, outline[]={.03f,.06f,.10f,.4f};
    constexpr float cream[]={1,.96f,.86f,1}, white[]={1,1,1,1}, light[]={.73f,.82f,.90f,1};
    constexpr float button[]={.18f,.26f,.34f,1}, hot[]={.28f,.39f,.49f,1};
    constexpr float accent[]={1,.79f,.34f,1}, focused[]={1,.87f,.51f,1};
    constexpr float ink[]={.10f,.13f,.16f,1}, field[]={.045f,.08f,.12f,1};
    const float s=std::min({r.width/738.f,r.height/512.f,1.30f});
    const float left=(r.width-650*s)*.5f,top=(r.height-424*s)*.5f;
    auto rect=[&](float x,float y,float w,float h,float radius,const float *color) {
        if(draw) r.RoundRect(left+x*s,top+y*s,w*s,h*s,radius*s,color);
    };
    auto text=[&](float x,float y,float size,std::string_view label,const float *color,float align=0.f){
        if(draw) r.Label(left+x*s-r.MeasureText(label,size*s)*align,top+y*s,size*s,label,color);
    };
    auto over=[&](float x,float y,float w,float h) {
        const float mx=app.inputFrame.cursorX-left,my=app.inputFrame.cursorY-top;
        return mx>=x*s && mx<(x+w)*s && my>=y*s && my<(y+h)*s;
    };
    auto action=[&](float x,float y,float w,std::string_view label,bool primary=false) {
        const bool hover=over(x,y,w,48);
        rect(x,y,w,48,10,primary ? (hover ? focused : accent) : (hover ? hot : button));
        text(x+w/2,y+12,23,i18n::Tr(label),primary ? ink : white,.5f);
        return !draw && app.inputFrame.mousePressed[0] && hover;
    };

    const bool first=name.empty();
    if(draw) r.Rect(0,0,float(r.width),float(r.height),.035f,.07f,.11f,.44f);
    rect(-3,5,656,426,26,outline);
    rect(0,0,650,424,23,bg);
    text(37,28,19,std::string("TEE 3D   ")+Version,accent);
    if(first && action(428,12,186,i18n::IsEnglish() ? "简体中文" : "English")) {
        i18n::English(!i18n::IsEnglish());
        return;
    }
    text(36,62,34,i18n::Tr(first ? "给自己取个名字" : "修改玩家名字"),cream);
    text(612,77,18,std::to_string(playertext::Letters(draft))+" / 16",light,1);
    rect(36,120,578,62,12,accent);
    rect(38,122,574,58,10,field);
    const float width=r.MeasureText(draft,27*s);
    if(draw && selected) r.RoundRect(left+49*s,top+133*s,width+9*s,35*s,4*s,hot);
    text(53,137,27,draft.empty() ? i18n::Tr("输入你的昵称") : std::string_view(draft),draft.empty() ? light : white);
    if(draw && !selected && (ClockMillis()/540)%2==0)
        r.RoundRect(left+53*s+width,top+137*s,2*s,27*s,s,accent);
    if(!draw && over(36,120,578,62)) selected=false;
    text(37,207,20,i18n::Tr("从已有配置导入昵称"),light);
    auto importName=[&](std::string value) {
        if(value.empty()) { hint="没有找到昵称，请选择配置文件或手动输入。"; return; }
        draft=std::move(value);
        selected=true;
        hint="已导入昵称，确认前还可以修改。";
    };
    if(action(36,241,177,"DDNet")) importName(Discover(true));
    if(action(224,241,193,"Teeworlds")) importName(Discover(false));
    if(action(428,241,186,"选择文件")) {
        auto file=Browse(app.hwnd);
        if(!file.empty()) importName(ReadConfig(file));
    }
    text(37,302,18,i18n::Tr(hint.empty() ? "只读取玩家名字，不会改动原配置。" : hint),hint.empty() ? light : accent);
    if(!first && action(36,347,155,"取消")) { open=false; return; }
    if(first) text(37,362,18,i18n::Tr("之后可以在设置里改名"),light);
    if(action(369,347,245,first ? "确认名字" : "保存名字",true) ||
       (!draw && app.inputFrame.keysPressed[VK_RETURN])) {
        auto clean=playertext::Name(draft);
        if(clean.empty()) { hint="请先输入有效的名字。"; return; }
        name=std::move(clean);
        open=false;
        app.SaveSettings();
        app.SendName();
        if(first && !app.start.Active()) app.SetPaused(false);
    }
}

void App::SendName()
{
    if(network.Connected() && !profile.name.empty())
        network.Command("name "+playertext::Encode(profile.name));
}

void App::ReceiveNames(std::string_view names)
{
    decltype(peerNames) next;
    std::istringstream in{std::string(names)};
    std::string word;
    while(in>>word) {
        if(word.size()<4 || word[1]!=':' || word[0]<'1' || word[0]>'8') return;
        auto value=playertext::Name(playertext::Decode(std::string_view(word).substr(2),playertext::MaxBytes));
        if(value.empty()) return;
        next[word[0]-'0']=std::move(value);
    }
    for(int i=1;i<int(peerNames.size());++i)
        if(!peerNames[i].empty() && peerNames[i]!=next[i]) chat.ClearPeer(i);
    peerNames=std::move(next);
}

std::string App::PeerName(int id) const
{
    if(id==network.Id() && !profile.name.empty()) return profile.name;
    if(id>0 && id<int(peerNames.size()) && !peerNames[id].empty()) return peerNames[id];
    return id ? i18n::Format("玩家 #{0}",{std::to_string(id)}) : i18n::Text("你");
}

std::string App::TargetName(int target) const
{
    if(target>=0) return i18n::Format("机器人 {0}",{std::to_string(target+1)});
    const int id=-target;
    const auto name=PeerName(id);
    return name==i18n::Format("玩家 #{0}",{std::to_string(id)}) ? name : name+"  #"+std::to_string(id);
}
} // namespace tee
