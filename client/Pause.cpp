#include "Game.h"
#include "Localization.h"
#include "TextEntry.h"
#include "Version.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>

namespace tee {
namespace {
using i18n::Tr;
using i18n::Format;

constexpr float white[]  = {1, 1, 1, 1};
constexpr float ink[]    = {.10f, .065f, .04f, 1};
constexpr float panel[]  = {.13f, .075f, .045f, .56f};
constexpr float tab[]    = {.13f, .075f, .045f, .58f};
constexpr float dark[]   = {.07f, .035f, .01f, .42f};
constexpr float hover[]  = {.62f, .42f, .21f, .80f};
constexpr float cream[]  = {1, .96f, .88f, .90f};
constexpr float muted[]  = {1, .95f, .85f, .62f};
constexpr float stripe[] = {1, .95f, .86f, .075f};
constexpr float gold[]   = {1, .83f, .49f, 1};

constexpr Proposal proposals[] = {Proposal::Map, Proposal::Kick, Proposal::Spectate};

std::string VoteTitle(Proposal type, int target, const App &app)
{
    if(type==Proposal::Map) return Format("更换地图：{0}",{ArenaName(ArenaId(target))});
    const auto name=target<0 && target==-app.network.Id() ? std::string(Tr("你")) : app.TargetName(target);
    return Format(type==Proposal::Kick ? "踢出玩家：{0}" : "移至旁观：{0}",{name});
}

std::string Tally(const Vote &vote)
{
    return Format("赞成 {0}    反对 {1}    共 {2} 人",
                  {std::to_string(vote.yes),std::to_string(vote.no),std::to_string(vote.total)});
}

struct Box {
    float x, y, w, h;
};

void SubmitAddress(App &app)
{
    auto &field=app.menu.address;
    if(!field.focused) app.ConnectRoom();
    else if(app.ConnectRoom(field.draft)) field={};
    else field.selected=true;
}

// All positions are relative to the upper navigation bar. Drawing and clicks
// walk the same controls, so hit regions scale with the actual client size.
class PauseMenu {
    App &app;
    Renderer &r;
    Menu &menu;
    bool paint;
    float scale, left, top;
    static constexpr float width=1096;
    static constexpr int pageSize=7;
    static constexpr Box addressBox{195,196,612,42}, connectBox{852,196,230,42};

    bool Over(Box b) const
    {
        const float x=app.inputFrame.cursorX-left, y=app.inputFrame.cursorY-top;
        return x>=b.x*scale && x<(b.x+b.w)*scale && y>=b.y*scale && y<(b.y+b.h)*scale;
    }

    void Fill(Box b, const float *color, float radius=6)
    {
        if(paint) r.RoundRect(left+b.x*scale,top+b.y*scale,b.w*scale,b.h*scale,radius*scale,color);
    }

    // Data from the player or a room is never a translation key.
    void RawText(Box b, std::string_view title, float size=23, const float *color=white, float align=.5f)
    {
        if(!paint) return;
        const float length=r.MeasureText(title,size*scale);
        if(length>(b.w-8)*scale) size*=(b.w-8)*scale/length;
        const float x=left+b.x*scale+(b.w*scale-r.MeasureText(title,size*scale))*align;
        r.Label(std::round(x), std::round(top+(b.y+(b.h-size)*.5f)*scale),
                size*scale,title,color,color==ink ? 0.f : 1.3f*scale);
    }

    void Text(Box b, std::string_view key, float size=23, const float *color=white, float align=.5f)
    {
        RawText(b,Tr(key),size,color,align);
    }

    bool Button(Box b, std::string_view title, bool selected=false, bool enabled=true,
                float size=23, const float *base=dark)
    {
        const bool hot=enabled && Over(b);
        Fill(b,selected ? cream : hot ? hover : base);
        Text(b,title,size,selected ? ink : enabled ? white : muted);
        return hot && !paint && app.inputFrame.mousePressed[0];
    }

    void Panel(float y, float height, std::string_view caption)
    {
        Fill({0,y,width,height},panel,8);
        Fill({0,y+31,width,height-31},dark,7);
        Text({0,y,width,31},caption,22);
    }

    void AddressField()
    {
        auto &field=menu.address;
        const auto &saved=app.network.Address();
        const bool hot=Over(addressBox);
        if(!paint) {
            if(hot && app.inputFrame.mousePressed[0]) {
                if(!field.focused) field.draft=saved;
                field.focused=field.selected=true;
            }
            return;
        }
        Text({28,196,162,42},"服务器地址",23,gold,0);
        Fill(addressBox,field.focused ? gold : hot ? hover : dark);
        Fill({197,198,608,38},field.selected ? cream : panel,5);
        // Keep non-loopback addresses out of screenshots unless explicitly editing.
        std::string_view label=field.focused ? field.draft : saved;
        if(!field.focused && !label.starts_with("127.")) label=Tr("已保存地址 · 点击修改");
        const float length=r.MeasureText(label,23*scale);
        const bool overflow=length>578*scale;
        if(overflow) label=Tr("地址过长，请重新输入");
        if(label.empty()) label=Tr("请输入 IPv4 或 IPv4:端口");
        RawText({211,196,585,42},label,23,field.selected ? ink : white,0);
        if(field.focused && !field.selected && !overflow && (ClockMillis()/500)%2==0)
            Fill({211+length/scale,205,2,24},gold,1);
    }

    void GamePage()
    {
        Panel(67,69,"游戏选项");
        if(Button({4,102,179,30},app.spectator ? "正在旁观" : "旁观",app.spectator,!app.spectator) ||
           Button({187,102,179,30},app.spectator ? "加入游戏" : "已加入",!app.spectator,app.spectator)) {
            app.SetSpectator(!app.spectator);
            app.SetPaused(false);
        }
        if(Button({370,102,133,30},"关于")) menu.page=Menu::About;
        if(Button({507,102,148,30},"主菜单",false,!app.network.Connected() && !app.network.Connecting())) {
            app.start.Open(app);
            return;
        }
        if(Button({659,102,179,30},"继续游戏")) app.SetPaused(false);
        if(Button({913,102,179,30},"退出游戏") && app.hwnd) RequestClose(app.hwnd);

        ConnectionPage();
    }

    void ConnectionPage()
    {
        const bool online=app.network.Connected(), pending=app.network.Connecting();
        Panel(151,128,online ? "联机对战" : "联机对战  /  首位玩家连接时自动创建房间");
        constexpr float green[]={.55f,.92f,.43f,1};
        if(online || pending) {
            Fill({28,209,15,15},online ? green : gold,8);
            RawText({57,196,755,42},app.network.RoomTitle(),26,gold,0);
        } else {
            AddressField();
            Text({695,241,387,31},"IPv4:端口   ·   默认端口 21451",19,muted,1);
        }
        auto status=app.network.Status();
        if(status.empty()) status=Tr(online ? "已连接" : pending ? "正在连接" : "本地游玩");
        RawText({28,241,online || pending ? 1038.f : 652.f,31},status+
                (online ? (app.network.Udp() ? "    UDP" : "    TCP") : ""),21,white,0);
        Text({0,287,width,26},std::string("Tee 3D   ")+Version,19,white,1);
        if(Button(connectBox,online ? "断开连接" : pending ? "取消连接" : "连接服务器")) {
            if(online || pending) app.DisconnectRoom();
            else SubmitAddress(app);
        }
    }

    void AboutPage()
    {
        Fill({0,67,width,414},panel,12);
        Fill({18,85,1060,378},dark,10);
        Text({50,104,650,66},"Tee 3D",51,gold,0);
        Text({782,104,240,66},Version,24,cream,1);
        Text({52,172,950,42},"创始与开发    hoamwtvoment",25,white,0);
        Text({52,219,950,40},"测试与贡献    100123   /   101024   /   kghlkjo   /   假分身   /   bau   /   ffs",23,white,0);
        Text({52,264,950,40},"AI 辅助开发    GPT-6.3 Astra",22,cream,0);
        Fill({52,324,992,2},stripe);
        Text({52,346,450,38},"作者 QQ     3592165443",24,gold,0);
        Text({555,346,480,38},"QQ 交流群     698247601",24,gold,0);
        if(Button({51,400,190,46},"返回")) {
            if(app.start.Active()) app.start.Open(app);
            else menu.page=Menu::Game;
        }
        if(Button({742,400,302,46},"进入贡献地图",false,true,23,hover)) app.EnterCredits();
    }

    void ConfirmCredits()
    {
        Fill({165,133,766,236},panel,15);
        Fill({175,143,746,216},dark,12);
        Text({183,161,730,50},"进入贡献地图需要断开服务器连接",30,gold);
        Text({183,217,730,34},"展厅仅供本地参观。取消或按 Esc 保留当前连接。",21);
        if(Button({228,282,280,50},"取消")) menu.page=Menu::About;
        else if(Button({588,282,280,50},"断开并进入",false,true,23,hover)) app.EnterCredits();
    }

    void BrowserPage()
    {
        const auto &rooms=app.browser.Rows();
        const auto state=app.browser.State();
        const bool loading=state==ServerBrowser::Status::Loading;
        const bool available=!app.network.Connected() && !app.network.Connecting();
        Panel(67,494,"服务器列表");
        Text({24,108,500,40},loading ? "正在刷新服务器列表…" :
            state==ServerBrowser::Status::Unavailable ? "列表服务不可用，仍可手动直连" :
            rooms.empty() ? "暂无公开房间" : Format("找到 {0} 个房间",{std::to_string(rooms.size())}),
            22,gold,0);
        if(Button({731,108,164,40},"手动直连")) {
            menu.page=Menu::Game;
            menu.ResetList();
            return;
        }
        if(Button({905,108,169,40},"刷新",false,!loading)) {
            menu.ResetList();
            app.console.Notice(i18n::Format("服务器列表请求：UDP {0}",{ServerAddress::Master()}));
            app.browser.Refresh(ServerAddress::Master());
            return;
        }
        if(rooms.empty()) return;
        const int offset=RosterOffset(int(rooms.size()),519);
        Text({26,153,342,33},"房间名称",20,muted,0);
        Text({386,153,147,33},"玩法",20,muted);
        Text({541,153,161,33},"地图",20,muted);
        Text({715,153,98,33},"人数",20,muted);
        Text({821,153,109,33},"延迟",20,muted);
        for(int i=offset;i<std::min(offset+pageSize,int(rooms.size()));++i) {
            const auto &room=rooms[i];
            const float y=187+46.f*(i-offset);
            Fill({7,y,width-14,44},i%2 ? dark : stripe);
            RawText({26,y,342,44},room.name,20,white,0);
            RawText({386,y,147,44},room.mode,17,muted);
            RawText({541,y,161,44},room.map,18);
            Text({715,y,98,44},std::to_string(room.players)+"/"+std::to_string(room.capacity),20);
            Text({821,y,109,44},room.ping<0 ? "—" : std::to_string(room.ping)+" ms",19,
                 room.ping<0 ? muted : gold);
            const bool full=room.players>=room.capacity;
            if(Button({941,y+4,133,36},full ? "已满" : "加入",false,available && !full,21)) {
                app.console.Notice(i18n::Format("服务器列表：正在加入 {0}  ·  {1}",{room.name,room.address.Text()}));
                app.ConnectRoom(room.address.Text());
                menu.page=Menu::Game;
                menu.ResetList();
                return;
            }
        }
    }

    int OtherPlayers() const
    {
        return int(std::count_if(app.bots.begin(),app.bots.end(),[](const Bot &b){ return !b.kicked; }));
    }

    // Leave enough room for the vote footer even at the minimum window size.
    int RosterOffset(int count,float y)
    {
        const int pages=std::max(1,(count+pageSize-1)/pageSize);
        menu.rosterPage=std::clamp(menu.rosterPage,0,pages-1);
        if(pages>1) {
            const int before=menu.rosterPage;
            if(Button({343,y,139,35},"上一页",false,before>0,21)) --menu.rosterPage;
            if(Button({614,y,139,35},"下一页",false,before+1<pages,21)) ++menu.rosterPage;
            if(before!=menu.rosterPage) menu.ClearSelection();
            Text({482,y,132,35},std::to_string(menu.rosterPage+1)+" / "+std::to_string(pages),21);
        }
        return menu.rosterPage*pageSize;
    }

    void Players()
    {
        const int count=OtherPlayers();
        const float height=129+48.f*std::min(count,pageSize);
        Panel(67,height+(count>pageSize ? 45 : 0),"玩家列表");
        const int offset=RosterOffset(count,67+height);
        Text({70,100,430,42},"玩家",21,muted,0);
        Text({530,100,240,42},"身份",21,muted);
        Text({803,100,260,42},"状态",21,muted);
        int row=0;
        auto player=[&](std::string_view name, std::string_view kind, int index, bool spectator, float respawn) {
            const float y=144+48.f*row;
            if(row%2==0) Fill({6,y,width-12,46},stripe);
            constexpr float sand[]={.78f,.64f,.40f,1};
            Fill({24,y+9,28,28},ink,14);
            Fill({26,y+11,24,24},sand,12);
            Fill({35,y+16,4,10},ink,2);
            Fill({42,y+16,4,10},ink,2);
            RawText({70,y,444,46},name,22,index<0 ? gold : white,0);
            Text({530,y,240,46},kind);
            std::string state=spectator ? "旁观" : "游戏中";
            if(!spectator && respawn>0) state=Format("{0} 秒后重生",{std::to_string(int(std::ceil(respawn)))});
            if(app.spectator && index>=0 && !spectator && respawn<=0) {
                bool current=app.following==index;
                if(Button({830,y+4,206,38},current ? "自由旁观" : "跟随视角",current)) {
                    app.following=current ? -1 : index;
                    app.UpdateCamera();
                    app.SetPaused(false);
                }
            } else Text({803,y,260,46},state,23,spectator ? muted : white);
            ++row;
        };
        const bool online=app.network.Connected();
        player(online ? app.TargetName(-app.network.Id()) : app.PeerName(0),
               online ? "在线玩家  ·  你" : "本地玩家",-1,app.spectator,app.respawn);
        int index=0;
        for(size_t i=0;i<app.bots.size();++i) {
            const Bot &b=app.bots[i];
            if(b.kicked || index++<offset) continue;
            player(app.TargetName(b.peerId ? -b.peerId : int(i)),b.peerId ? "在线玩家" : "机器人",
                   int(i),b.spectator,b.respawn);
            if(row>pageSize) break;
        }
    }

    void Server()
    {
        int observers=app.spectator ? 1 : 0;
        for(const auto &b : app.bots) if(!b.kicked && b.spectator) ++observers;
        const int elapsed=int(app.time);
        Panel(67,367,"服务器信息");
        int row=0;
        auto detail=[&](std::string_view name, std::string_view value) {
            float y=104+46.f*row;
            if(row%2==0) Fill({6,y,width-12,44},stripe);
            Text({33,y,300,44},name,23,muted,0);
            RawText({352,y,710,44},value,23,white,0);
            ++row;
        };
        const bool online=app.network.Connected();
        detail("服务器",online ? std::string_view(app.network.RoomTitle()) : Tr("本地练习场"));
        detail("游戏模式",Tr(online ? "联机对战" : "离线对战"));
        detail("当前地图",ArenaName(app.arena.id));
        detail("客户端版本",Version);
        detail("玩家人数",Format("{0} 人游戏中    {1} 人旁观",
               {std::to_string(OtherPlayers()+1-observers),std::to_string(observers)}));
        detail("游戏时间",std::to_string(elapsed/60)+(elapsed%60<10 ? ":0" : ":")+std::to_string(elapsed%60));
        detail("投票规则",Tr(online ? "每人一票，投出后不可修改，机器人不参与表决" :
                                "只有本地玩家可以投票，机器人不参与表决"));
    }

    void Settings()
    {
        Panel(67,427,"设置");
#ifdef _WIN32
        if(Button({34,68,268,29},i18n::Text("切换到 Ninslash 模式"),false,true,19)) {
            app.switchMode=true;
            return;
        }
#endif
        if(Button({817,68,244,29},i18n::IsEnglish() ? "简体中文" : "English",false,true,20)) {
            i18n::English(!i18n::IsEnglish());
            app.SaveSettings();
            return;
        }
        auto slider=[&](Menu::Slider id, float y, std::string_view name, float &value,
                        float minimum,float maximum,float step) {
            Text({34,y,250,42},name,23,white,0);
            std::string label;
            if(id==Menu::Zoom) {
                label=std::to_string(value);
                label.resize(label.find('.')+3);
            } else if(id==Menu::Fov) label=std::to_string(int(std::lround(value)))+"°";
            else label=std::to_string(int(std::lround(value*100)))+"%";
            Text({814,y,112,42},label,23,gold);
            if(Button({288,y,52,42},"-",false,value>minimum,27)) value=std::max(minimum,value-step);
            if(Button({935,y,52,42},"+",false,value<maximum,27)) value=std::min(maximum,value+step);
            constexpr float x=367,w=427;
            const Box track{x,y,w,42};
            if(!paint && app.inputFrame.mousePressed[0] && Over(track)) menu.dragging=id;
            if(!paint && menu.dragging==id) {
                float ratio=((app.inputFrame.cursorX-left)/scale-x)/w;
                value=std::clamp(minimum+std::round((maximum-minimum)*ratio/step)*step,minimum,maximum);
            }
            const float done=w*(value-minimum)/(maximum-minimum);
            Fill({x,y+16,w,10},dark,5);
            Fill({x,y+16,done,10},gold,5);
            Fill({x+done-9,y+12,18,18},Over(track) ? white : cream,9);
        };
        slider(Menu::Volume,118,"音效音量",app.volume,0,1,.05f);
        constexpr float base=.0032f;
        float sensitivity=app.sensitivity/base;
        slider(Menu::Sensitivity,179,"鼠标灵敏度",sensitivity,.1f,5.f,.1f);
        if(!paint) app.sensitivity=sensitivity*base;
        float distance=app.cameraDistance,angle=app.r.fovDegrees;
        slider(Menu::Zoom,240,"镜头距离  Zoom",distance,4.65f,11.f,.05f);
        slider(Menu::Fov,301,"垂直视野  FOV",angle,45,105,1);
        if(!paint && (distance!=app.cameraDistance || angle!=app.r.fovDegrees)) {
            if(app.spectator) app.cameraDistance=distance;
            else if(distance!=app.cameraDistance) app.ChangeView(app.firstPerson,distance);
            app.r.SetFov(angle);
            app.UpdateCamera();
        }
        if(menu.dragging!=Menu::None && !paint) return;
        if(Button({34,369,248,42},app.muted ? "取消静音" : "静音",app.muted)) {
            app.muted=!app.muted;
            app.audio.SetMuted(app.muted);
        }
        if(Button({294,369,248,42},app.showFps ? "隐藏实时数据" : "显示实时数据",app.showFps))
            app.showFps=!app.showFps;
        if(Button({554,369,248,42},"修改名字")) app.profile.Edit();
        if(Button({815,369,246,42},"恢复默认")) {
            app.sensitivity=base;
            app.volume=1;
            app.showFps=true;
            app.muted=false;
            app.audio.SetMuted(false);
            app.r.SetFov(56);
            if(app.spectator) app.cameraDistance=6.75f;
            else app.ChangeView(app.firstPerson,6.75f);
            app.SetViewMode(0);
            app.UpdateCamera();
        }
        constexpr const char *views[]={"第三人称","第一人称  F5","过肩视角  F6","正面视角  F7"};
        for(int mode=0;mode<4;++mode) {
            if(Button({34+260.f*mode,428,248,42},views[mode],app.ViewMode()==mode,!app.spectator)) {
                app.SetViewMode(mode);
                app.UpdateCamera();
            }
        }
    }

    void VotePage()
    {
        const bool online=app.network.Connected();
        if(app.vote.active) {
            const Vote &vote=app.vote;
            Panel(67,online ? 205.f : 165.f,"投票进行中");
            RawText({0,104,width,56},VoteTitle(vote.type,vote.target,app),25,gold);
            if(online)
                RawText({0,156,width,36},Format("{0}       剩余 {1} 秒",
                        {Tally(vote),std::to_string(int(std::ceil(vote.remaining)))}),22);
            const float y=online ? 207.f : 167.f;
            const bool voted=vote.choice!=0;
            if(Button({300,y,226,42},vote.choice>0 ? "已赞成" : "F3  赞成",vote.choice>0,!voted))
                app.CastVote(true);
            else if(Button({570,y,226,42},vote.choice<0 ? "已反对" : "F4  反对",vote.choice<0,!voted))
                app.CastVote(false);
            return;
        }

        constexpr const char *categories[]={"更换地图","踢出玩家","移至旁观"};
        for(int i=0;i<3;++i) {
            if(Button({366.f*i,42,364,37},categories[i],menu.category==i,true,23,tab)) {
                menu.category=i;
                menu.ResetList();
            }
        }
        const Proposal type=proposals[menu.category];
        const bool map=type==Proposal::Map;
        const auto &maps=ArenaMaps().entries;
        const int count=map ? int(maps.size()) : OtherPlayers();
        const float footer=118+48.f*std::clamp(count,1,pageSize);
        Panel(79,footer-79+67+(count>pageSize ? 45 : 0),map ? "地图" : "玩家");
        const int offset=RosterOffset(count,footer+67);
        int row=0;
        int selectedIndex=-1;
        auto option=[&](int target, std::string_view name, std::string_view note, bool enabled, int peer=0) {
            const Box area={7,116+48.f*row,width-14,45};
            // Peer entries can change index between selection and submit.
            // Resolve the ID against this frame's list, never a replacement row.
            const bool selected=enabled && peer==menu.selectedPeer && (peer || menu.target==target);
            if(Button(area,"",selected,enabled,23,row%2 ? dark : stripe)) {
                menu.target=target;
                menu.selectedPeer=peer;
            }
            RawText({32,area.y,590,area.h},name,24,selected ? ink : enabled ? white : muted,0);
            Text({655,area.y,405,area.h},note,22,selected ? ink : muted,1);
            if(selected) selectedIndex=target;
            ++row;
        };
        if(map) {
            for(int i=offset;i<count && row<pageSize;++i) {
                const auto id=maps[i].id;
                const bool current=app.arena.id==id;
                option(int(id),ArenaName(id),current ? "当前地图" :
                       id==ArenaId::Baseplate ? "测试平地" : "立体竞技场",!current);
            }
        } else {
            int index=0;
            for(size_t i=0;i<app.bots.size();++i) {
                const Bot &bot=app.bots[i];
                if(bot.kicked || index++<offset) continue;
                option(int(i),app.TargetName(bot.peerId ? -bot.peerId : int(i)),
                       bot.spectator ? "正在旁观" : "游戏中",type==Proposal::Kick || !bot.spectator,bot.peerId);
                if(row==pageSize) break;
            }
            if(!row) Text({0,116,width,45},"没有可选玩家",23,muted);
        }
        const bool valid=selectedIndex>=0;
        const int target=menu.selectedPeer ? -menu.selectedPeer : selectedIndex;
        if(valid) RawText({26,footer,762,61},VoteTitle(type,target,app),22,gold,0);
        else Text({26,footer,762,61},map ? "请选择要更换的地图" : "请选择一名玩家",22,muted,0);
        if(Button({852,footer+10,230,41},"发起投票",false,valid,23,valid ? hover : dark)) {
            app.StartVote(type,selectedIndex);
            if(online || app.vote.active) {
                menu={};
                app.SetPaused(false);
            }
        }
    }

public:
    PauseMenu(App &game, bool draw)
        : app(game), r(game.r), menu(game.menu), paint(draw),
          scale(std::min({std::max(r.height/1080.f,.76f),r.width/1190.f,r.height/640.f})),
          left((r.width-width*scale)*.5f), top(53*scale) {}

    void Run()
    {
        if(scale<=0) return;
        const auto &pin=app.network.PendingPin();
        if(!pin.empty()) {
            Panel(96,338,"首次连接此房间");
            RawText({32,148,1032,40},app.network.Address(),28,gold);
            Text({32,199,1032,36},"请与房主核对服务器窗口中的 SHA-256 指纹，一致后再信任。",23);
            RawText({32,245,1032,34},pin.substr(0,32),26);
            RawText({32,279,1032,34},pin.substr(32),26);
            if(Button({165,355,360,50},"取消连接"))
                app.network.AnswerPin(app,false);
            else if(Button({571,355,360,50},"信任并连接"))
                app.network.AnswerPin(app,true);
            return;
        }
        if(app.start.AtHome()) {
            app.start.Panel(app,paint);
            return;
        }
        if(!paint && app.inputFrame.mousePressed[0] && !Over(addressBox) && !Over(connectBox))
            menu.address={};
        if(paint) r.Rect(0,0,float(r.width),float(r.height),.10f,.06f,.025f,.12f);
        if(menu.page==Menu::ConfirmCredits) {
            ConfirmCredits();
            return;
        }
        if(app.start.Active()) {
            if(Button({0,0,258,42},app.network.Connecting() ? "取消连接并返回" : "返回主菜单   Esc",false,true,22,tab)) {
                app.start.Open(app);
                return;
            }
            if(menu.page==Menu::Browser) BrowserPage();
            else if(menu.page==Menu::Settings) Settings();
            else if(menu.page==Menu::About) AboutPage();
            else ConnectionPage();
            return;
        }
        if(Button({(r.width-left)/scale-40,-53,40,39},"X",false,true,25,tab)) {
            app.SetPaused(false);
            return;
        }
        constexpr const char *tabs[]={"游戏","玩家","服务器信息","发起投票","服务器列表","设置"};
        for(int i=0;i<int(std::size(tabs));++i) {
            float x=i==Menu::Settings ? width-179 : i*183.f;
            if(Button({x,0,179,37},tabs[i],menu.page==i,true,26,tab)) {
                menu.page=Menu::Page(i);
                menu.ResetList();
                if(menu.page==Menu::Browser) {
                    app.console.Notice(i18n::Format("服务器列表请求：UDP {0}",{ServerAddress::Master()}));
                    app.browser.Refresh(ServerAddress::Master());
                }
                return;
            }
        }
        switch(menu.page) {
        case Menu::Game:     GamePage(); break;
        case Menu::Players:  Players(); break;
        case Menu::Server:   Server(); break;
        case Menu::Vote:     VotePage(); break;
        case Menu::Browser:  BrowserPage(); break;
        case Menu::Settings: Settings(); break;
        case Menu::About:    AboutPage(); break;
        case Menu::ConfirmCredits: break;
        }
    }
};

} // namespace

void App::SetPaused(bool value)
{
    if(profile.open && !value) return;
    if(paused==value) return;
    paused=value;
    menu.address={};
    if(paused) console.Close();
    chat.open=false;
    emotes.Cancel();
    audio.SetPaused(paused);
    scoreboard=false;
    inputFrame={};
    if(paused && network.Connected()) network.Controls(*this,true);
    input.SetGameplayCapture(!paused);
}

void App::UpdatePause()
{
    if(!network.PendingPin().empty()) {
        if(inputFrame.keysPressed[VK_ESCAPE]) network.AnswerPin(*this,false);
        else if(inputFrame.mousePressed[0]) PauseMenu(*this,false).Run();
        return;
    }
    if(paused && menu.page==Menu::ConfirmCredits) {
        if(inputFrame.keysPressed[VK_ESCAPE]) menu.page=Menu::About;
        else if(inputFrame.mousePressed[0]) PauseMenu(*this,false).Run();
        return;
    }
    if(paused && !start.Active() && menu.page==Menu::About && inputFrame.keysPressed[VK_ESCAPE]) {
        menu.page=Menu::Game;
        return;
    }
    const auto browserBefore=browser.State();
    browser.Poll();
    if(browserBefore==ServerBrowser::Status::Loading && browser.State()!=browserBefore) {
        if(browser.State()==ServerBrowser::Status::Ready)
            console.Notice(i18n::Format("服务器列表响应：收到 {0} 个房间",{std::to_string(browser.Rows().size())}));
        else if(browser.State()==ServerBrowser::Status::Unavailable)
            console.Notice(i18n::Text("服务器列表响应失败：仍可手动直连"),true);
    }
    if(start.AtHome()) {
        start.Panel(*this,false);
        return;
    }
    auto &field=menu.address;
    if(menu.page!=Menu::Game || network.Connected() || network.Connecting()) field={};
    if(field.focused) {
        const auto &keys=inputFrame.keysPressed;
        if(keys[VK_ESCAPE]) { field={}; return; }
        const bool ctrl=inputFrame.keysDown[VK_CONTROL];
        if(ctrl && keys['A']) field.selected=true;
        if(!inputFrame.text.empty() || keys[VK_BACK] || keys[VK_DELETE] || (ctrl && keys['V'])) {
            if(field.selected) field.draft.clear();
            field.selected=false;
            EditLine(hwnd,inputFrame,field.draft);
        }
        if(keys[VK_RETURN]) { SubmitAddress(*this); return; }
    }
    if(inputFrame.keysPressed[VK_ESCAPE]) {
        if(start.Active()) { start.Open(*this); return; }
        if(!paused) menu={};
        SetPaused(!paused);
        return;
    }
    if(!inputFrame.mouseDown[0] || inputFrame.mousePressed[0]) menu.dragging=Menu::None;
    if(inputFrame.keysPressed[VK_RETURN] && !start.Active()) SetPaused(false);
    else if(inputFrame.keysPressed[VK_RETURN] && menu.page==Menu::Game && !network.Connecting())
        SubmitAddress(*this);
    else if(vote.active && !vote.choice && menu.page==Menu::Vote &&
            (inputFrame.keysPressed[VK_F3] || inputFrame.keysPressed[VK_F4]))
        CastVote(inputFrame.keysPressed[VK_F3]);
    else if(inputFrame.mousePressed[0] || menu.dragging!=Menu::None) PauseMenu(*this,false).Run();
}

void App::DrawPause()
{
    PauseMenu(*this,true).Run();
}

void App::DrawVote()
{
    if(!vote.active || paused || console.open || scoreboard) return;
    constexpr float yes[]={.58f,1,.48f,1}, no[]={1,.54f,.49f,1};
    const float s=std::min({std::max(r.height/900.f,.72f),r.width/760.f,r.height/480.f});
    const float x=14*s, y=123*s;
    const bool online=network.Connected();
    const std::string title=VoteTitle(vote.type,vote.target,*this);
    const float w=std::max(338*s,r.MeasureText(title,22*s)+98*s);
    r.RoundRect(x,y,w,(online ? 125 : 98)*s,10*s,panel);
    r.Label(x+14*s,y+9*s,22*s,title,white,1.25f*s);
    const auto seconds=Format("{0} 秒",{std::to_string(int(std::ceil(vote.remaining)))});
    const float right=x+w-14*s;
    r.Label(right-r.MeasureText(seconds,20*s),y+10*s,20*s,seconds,gold,1.25f*s);
    r.RoundRect(x+14*s,y+42*s,w-28*s,6*s,3*s,dark);
    r.RoundRect(x+14*s,y+42*s,(w-28*s)*std::clamp(vote.remaining/15.f,0.f,1.f),6*s,3*s,gold);
    if(online) r.Label(x+14*s,y+56*s,20*s,Tally(vote),white,1.25f*s);
    const float actions=y+(online ? 87 : 60)*s;
    if(vote.choice) {
        r.Label(x+14*s,actions,22*s,Tr(vote.choice>0 ? "已赞成" : "已反对"),vote.choice>0 ? yes : no,1.25f*s);
    } else {
        r.Label(x+14*s,actions,22*s,Tr("F3  赞成"),yes,1.25f*s);
        const auto against=Tr("F4  反对");
        r.Label(right-r.MeasureText(against,22*s),actions,22*s,against,no,1.25f*s);
    }
}

} // namespace tee
