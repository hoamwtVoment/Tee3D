#include "Game.h"
#include "PlayerText.h"
#include "TextEntry.h"
#include "Version.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>

namespace ninslash {
namespace {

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
constexpr ArenaId maps[] = {ArenaId::Baseplate, ArenaId::DM1};

std::string VoteTitle(Proposal type, int target, const App &app)
{
    if(type==Proposal::Map) return VoteSubject(type,ArenaLabel(ArenaId(target)));
    const std::string name=target<0 && target==-app.network.Id() ? "你" : app.TargetName(target);
    return VoteSubject(type,name);
}

std::string Tally(const Vote &vote)
{
    return "赞成 " + std::to_string(vote.yes) + "    反对 " + std::to_string(vote.no) +
           "    共 " + std::to_string(vote.total) + " 人";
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

    void Text(Box b, std::string_view title, float size=23, const float *color=white, float align=.5f)
    {
        if(!paint) return;
        const float x=left+b.x*scale+(b.w*scale-r.MeasureText(title,size*scale))*align;
        r.Label(std::round(x), std::round(top+(b.y+(b.h-size)*.5f)*scale),
                size*scale,title,color,color==ink ? 0.f : 1.3f*scale);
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
        if(!field.focused && !label.starts_with("127.")) label="已保存地址 · 点击修改";
        const float length=r.MeasureText(label,23*scale);
        const bool overflow=length>578*scale;
        if(overflow) label="地址过长，请重新输入";
        if(label.empty()) label="请输入 IPv4 或 IPv4:端口";
        Text({211,196,585,42},label,23,field.selected ? ink : white,0);
        if(field.focused && !field.selected && !overflow && (GetTickCount64()/500)%2==0)
            Fill({211+length/scale,205,2,24},gold,1);
    }

    bool Tile(Box b, std::string_view label, bool primary=false, float size=22)
    {
        constexpr float amber[]={1,.73f,.19f,1},sun[]={1,.86f,.42f,1};
        constexpr float navy[]={.053f,.123f,.205f,.94f},blue[]={.08f,.31f,.45f,1};
        constexpr float edge[]={.69f,.36f,.065f,1},shadow[]={.02f,.05f,.12f,.72f};
        const bool hot=Over(b);
        Fill({b.x,b.y+4,b.w,b.h},primary ? edge : shadow,11);
        Fill(b,primary ? (hot ? sun : amber) : (hot ? blue : navy),11);
        Text(b,label,size,primary ? ink : white);
        return !paint && hot && app.inputFrame.mousePressed[0];
    }

    void OnlinePage(bool enter)
    {
        constexpr float board[]={.027f,.067f,.128f,.97f},cell[]={.09f,.16f,.25f,1},mint[]={.45f,1,.86f,1};
        auto &net=app.network;
        auto &field=menu.address;
        const bool busy=net.Connecting();
        const std::string endpoint=field.focused ? field.draft : net.Address();
        Fill({0,58,width,524},board,16);
        Text({25,75,418,54},menu.creating ? "创建房间" : "联机对战",34,white,0);
        Text({25,139,1046,36},net.Status().empty() ? "同一服务器的玩家可以浏览和加入房间" :
             net.Status(),21,mint,0);
        if(busy) {
            Text({0,267,width,60},net.Status(),27);
            if(Tile({438,371,220,48},"取消请求")) app.DisconnectRoom();
            return;
        }
        if(menu.creating) {
            auto create=[&] {
                if(net.Create(menu.roomTarget,menu.roomName,menu.roomMap)) menu.editingRoom=false;
            };
            if(Tile({865,79,204,44},"返回列表",false,21)) {
                menu.creating=menu.editingRoom=false;
                return;
            }
            Text({28,196,162,42},"房间名字",23,gold,0);
            constexpr Box nameBox{195,192,680,52};
            Fill(nameBox,menu.editingRoom ? mint : cell);
            Fill({197,194,676,48},menu.selectRoomName ? cream : cell);
            const auto &name=menu.roomName;
            Text({212,192,639,52},name.empty() ? "输入房间名" : name,24,menu.selectRoomName ? ink : white,0);
            if(paint && menu.editingRoom && !menu.selectRoomName && (GetTickCount64()/500)%2==0)
                Fill({212+r.MeasureText(name,24*scale)/scale,202,2,32},mint,1);
            Text({894,192,170,52},std::to_string(playertext::Letters(name))+" / 16",22,cream);
            if(!paint && app.inputFrame.mousePressed[0]) {
                menu.editingRoom=Over(nameBox);
                menu.selectRoomName=false;
            }
            Text({28,276,162,52},"初始地图",23,gold,0);
            if(Tile({195,276,198,52},"DM1 空岛",menu.roomMap==ArenaId::DM1)) menu.roomMap=ArenaId::DM1;
            if(Tile({408,276,218,52},"Baseplate",menu.roomMap==ArenaId::Baseplate)) menu.roomMap=ArenaId::Baseplate;
            if(Tile({641,276,330,52},ArenaLabel(app.randomMap),Generated(menu.roomMap))) menu.roomMap=app.randomMap;
            if(Tile({195,356,198,43},"换随机种子",false,20)) {
                app.RollMap();
                menu.roomMap=app.randomMap;
            }
            Text({195,418,850,40},"公开房间   /   最多 8 人   /   所有玩家离开后自动关闭",21,cream,0);
            if(Tile({695,492,372,56},"创建并加入",true,25) || enter) create();
            return;
        }
        if(Tile({587,79,222,44},"刷新列表",false,21) || enter) {
            menu.roomPage=0;
            if(net.Refresh(endpoint)) field={};
            return;
        }
        if(Tile({823,79,246,44},"创建房间",true,21)) {
            if(!ServerAddress::Parse(endpoint)) { net.Refresh(endpoint); return; }
            menu.roomTarget=endpoint;
            menu.roomName=playertext::Name(app.profile.name+"的房间");
            menu.roomMap=app.startMap;
            menu.creating=menu.editingRoom=menu.selectRoomName=true;
            field={};
            return;
        }
        AddressField();
        if(Tile(connectBox,"直连公共大厅",false,20)) { SubmitAddress(app); return; }
        Text({30,253,400,36},"房间名",20,gold,0);
        Text({482,253,303,36},"当前地图",20,gold,0);
        Text({791,253,94,36},"人数",20,gold);
        const auto &rooms=net.Rooms();
        if(field.focused) {
            Text({0,355,width,53},"输入 IPv4 或 IPv4:端口，按 Enter 获取列表",23,cream);
            return;
        }
        if(rooms.empty()) {
            Text({0,355,width,53},net.Listed() ? "还没有房间，创建一个吧" : "点击「刷新列表」查看这台服务器上的房间",24,cream);
            return;
        }
        constexpr int perPage=4;
        const int pages=(int(rooms.size())+perPage-1)/perPage;
        menu.roomPage=std::min(menu.roomPage,pages-1);
        for(int i=0;i<perPage;i++) {
            const int index=menu.roomPage*perPage+i;
            if(index>=int(rooms.size())) break;
            const auto &row=rooms[index];
            const float y=292+i*55.f;
            Fill({20,y,1056,50},cell);
            Text({35,y,430,50},row.name,23,white,0);
            Text({482,y,303,50},ArenaLabel(row.map),21,cream,0);
            Text({791,y,94,50},std::to_string(row.users)+" / 8",21,mint);
            if(Button({914,y+5,151,40},row.users==8 ? "已满" : "加入",false,row.users<8,21,tab)) {
                net.Join(row.number);
                return;
            }
        }
        if(pages>1) {
            if(Button({711,524,115,40},"上一页",false,menu.roomPage>0,19,cell)) --menu.roomPage;
            Text({831,524,109,40},std::to_string(menu.roomPage+1)+" / "+std::to_string(pages),20);
            if(Button({945,524,125,40},"下一页",false,menu.roomPage+1<pages,19,cell)) ++menu.roomPage;
        }
    }

    void Front()
    {
        const bool enter=!paint && app.inputFrame.keysPressed[VK_RETURN];
        constexpr float mint[]={.45f,1,.86f,1},amber[]={1,.77f,.22f,1},shade[]={.02f,.07f,.16f,.9f};
        if(menu.page==Menu::Home || menu.page==Menu::Start) {
            scale=std::min(r.width/1280.f,r.height/720.f);
            left=.075f*r.width;
            top=(r.height-720*scale)*.5f;
            if(paint) r.MenuShade();
            if(menu.page==Menu::Home) {
                const float right=(r.width-left)/scale-45;
                const auto &name=app.profile.name;
                const float w=std::clamp(r.MeasureText(name,19*scale)/scale+132,172.f,490.f);
                if(Tile({right-w,32,w,44},name.empty() ? "设置昵称" : name+"   /   改名",false,19)) {
                    app.profile.Edit();
                    return;
                }
                const float y=app.canResume ? 31.f : 70.f;
                if(paint) {
                    const float size=164*scale;
                    const float origin=left+(400*scale-r.MeasureText("TEE3D",size))*.5f;
                    const float x=origin+r.MeasureText("TEE",size);
                    for(int offset:{7,0}) {
                        r.Label(origin,top+(y-19+offset)*scale,size,"TEE",offset ? shade : white,4*scale);
                        r.Label(x,top+(y-19+offset)*scale,size,"3D",offset ? shade : amber,4*scale);
                    }
                }
                Fill({2,y+158,85,4},mint,2);
                Text({87,y+141,226,36},"N I N S L A S H",24,mint);
                Fill({313,y+158,85,4},mint,2);
                float row=y+222;
                if(app.canResume) {
                    if(Tile({0,row,400,62},"继续游戏",true,28) || enter) { app.PlayLocal(true); return; }
                    row+=76;
                }
                if(Tile({0,row,400,62},app.canResume ? "新建本地对局" : "开始游戏",!app.canResume,28) || enter) {
                    menu.page=Menu::Start;
                    if(name.empty()) app.profile.Edit();
                    return;
                }
                if(Tile({0,row+76,400,58},"联机对战",false,25)) {
                    menu.page=Menu::Online;
                    if(name.empty()) app.profile.Edit();
                    return;
                }
                if(Tile({0,row+151,140,53},"角色换装")) {
                    menu.page=Menu::Wardrobe;
                    menu.draft=app.outfit;
                }
                if(Tile({151,row+151,119,53},"背包")) app.OpenPack();
                if(Tile({281,row+151,119,53},"武器库")) { menu.page=Menu::Armory; menu.angle=.24f; }
                if(Tile({0,row+219,112,49},"设置",false,20)) menu.page=Menu::Settings;
                if(Tile({123,row+219,154,49},"操作指南",false,20)) menu.page=Menu::Guide;
                if(Tile({288,row+219,112,49},"退出",false,20)) menu.page=Menu::Quit;
                Text({0,657,400,30},std::string("TEE 3D   /   ")+Version,17,cream,0);
            } else {
                if(Tile({0,45,145,43},"返回主页",false,19)) { app.SetPaused(false); return; }
                Text({0,114,440,70},"本地练习",49,white,0);
                Text({0,197,440,32},"选择地图",22,mint,0);
                const bool dm=app.startMap==ArenaId::DM1, random=Generated(app.startMap);
                if(random) {
                    if(Tile({531,45,219,47},menu.editingSeed ? "种子   "+menu.seedDraft+"_" :
                            "种子   "+std::to_string(int(app.randomMap)),false,21)) {
                        menu.editingSeed=true;
                        menu.seedDraft.clear();
                        return;
                    }
                    if(Tile({764,45,174,47},Mirrored(app.randomMap) ? "镜像   开" : "镜像   关",false,21)) {
                        menu.editingSeed=false;
                        app.startMap=app.randomMap=ArenaId(int(app.randomMap)+(Mirrored(app.randomMap) ? -450000 : 450000));
                    }
                    if(Tile({952,45,155,47},"换一张",true,21)) {
                        menu.editingSeed=false;
                        app.RollMap();
                    }
                    Text({531,104,576,36},menu.editingSeed ? "输入 6 位数字，首位不能为 0     Esc  取消" :
                         "点击种子输入编号    /    R  换一张",18,white);
                    if(!paint && app.inputFrame.mousePressed[0]) menu.editingSeed=false;
                }
                if(Tile({0,242,222,57},"DM1   空岛",dm)) app.startMap=ArenaId::DM1;
                if(Tile({0,313,222,57},"Baseplate   训练场",!dm && !random,20)) app.startMap=ArenaId::Baseplate;
                if(Tile({235,242,185,128},"随机生成",random,25)) {
                    if(random) app.RollMap();
                    else app.startMap=app.randomMap;
                }
                if(Tile({0,401,222,52},app.trainingBots ? "机器人   开启" : "机器人   关闭"))
                    app.trainingBots=!app.trainingBots;
                constexpr const char *levels[]={"固定靶","AI   简单","AI   普通","AI   困难"};
                if(Tile({235,401,185,52},levels[app.difficulty])) {
                    app.difficulty=(app.difficulty+1)%4;
                    app.trainingBots=true;
                }
                if(random) {
                    Fill({531,631,576,46},shade,10);
                    Text({531,631,576,46},"绿池腐蚀    /    蓝箭头传送    /    红灯喷火或激光    /    避开锯刃",19);
                }
                if(Tile({0,467,420,52},app.allWeapons ? "出生装备         全部武器" : "出生装备         标准装备"))
                    app.allWeapons=!app.allWeapons;
                if(Tile({0,565,420,65},"进入游戏",true,28) || enter) app.PlayLocal(false);
                Text({0,644,420,32},app.canResume ? "进入后将替换当前本地对局" : "Enter  进入游戏       Esc  返回",18,cream);
            }
            return;
        }
        if(paint) r.Rect(0,0,float(r.width),float(r.height),.02f,.06f,.13f,.65f);
        if(Tile({0,0,162,40},"返回主页",false,19)) { app.SetPaused(false); return; }
        if(menu.page==Menu::Online) {
            OnlinePage(enter);
        } else if(menu.page==Menu::Quit) {
            Fill({270,165,556,222},shade,18);
            Text({270,198,556,57},"确定退出游戏？",32);
            if(Tile({313,291,215,52},"取消")) app.SetPaused(false);
            if((Tile({568,291,215,52},"退出游戏",true) || enter) && app.hwnd) PostMessageW(app.hwnd,WM_CLOSE,0,0);
        } else if(menu.page==Menu::Guide) {
            Fill({147,65,802,530},shade,16);
            Text({147,89,802,62},"操作指南",34);
            constexpr const char *keys[]={"W A S D","空格","鼠标左键 / 右键","滚轮","I  /  F9","F5  /  F6  /  F7","Tab  /  Esc","T"};
            constexpr const char *tips[]={"移动","跳跃，空中再按一次二段跳","使用武器 / 发射钩索","切换武器","打开背包 / 武器库","切换视角","查看战况 / 暂停菜单","联机聊天"};
            for(int i=0;i<8;i++) {
                Text({197,157+i*46.f,235,42},keys[i],22,mint,0);
                Text({480,157+i*46.f,454,42},tips[i],22,white,0);
            }
            Text({147,533,802,40},"钩索准星    绿色可钩地形    蓝色可钩角色    橙色超距    白色无目标",21,mint);
        } else if(menu.page==Menu::Settings) Settings();
        else if(menu.page==Menu::Wardrobe) Wardrobe();
        else if(menu.page==Menu::Armory) Armory();
        else if(menu.page==Menu::Backpack) Backpack();
    }

    void GamePage()
    {
        Panel(67,69,"游戏选项");
        if(Button({16,68,179,30},"背包   I",false,true,20)) { app.OpenPack(); return; }
        if(Button({4,102,179,30},app.spectator ? "正在旁观" : "旁观",app.spectator,!app.spectator) ||
           Button({187,102,179,30},app.spectator ? "加入游戏" : "已加入",!app.spectator,app.spectator)) {
            app.SetSpectator(!app.spectator);
            app.SetPaused(false);
        }
        if(Button({396,102,214,30},"武器库   F9")) {
            menu.page=Menu::Armory;
            menu.angle=.24f;
        }
        if(Button({659,102,179,30},"继续游戏")) app.SetPaused(false);
        if(Button({913,102,179,30},"退出游戏") && app.hwnd) PostMessageW(app.hwnd,WM_CLOSE,0,0);

        const bool online=app.network.Connected(), pending=app.network.Connecting();
        Panel(151,128,online ? "联机对战" : "联机对战  /  首位玩家连接时自动创建房间");
        constexpr float green[]={.55f,.92f,.43f,1};
        if(online || pending) {
            Fill({28,209,15,15},online ? green : gold,8);
            Text({57,196,755,42},app.network.RoomTitle(),26,gold,0);
        } else {
            AddressField();
            Text({695,241,387,31},"IPv4:端口   ·   默认端口 21451",19,muted,1);
        }
        auto status=app.network.Status();
        if(status.empty()) status=online ? "已连接" : pending ? "正在连接" : "本地游玩";
        Text({28,241,785,31},std::string(status)+(online ? (app.network.Udp() ? "    UDP" : "    TCP") : ""),21,white,0);
        Text({0,287,width,26},std::string("Tee 3D   ")+Version,19,white,1);
        if(Button({365,334,366,47},online ? "断开并返回主菜单" : "返回主菜单")) {
            app.EnterHome(!online || app.canResume);
            return;
        }
        if(Button(connectBox,online ? "断开连接" : pending ? "取消连接" : "连接服务器")) {
            if(online || pending) app.DisconnectRoom();
            else SubmitAddress(app);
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
            const auto look=index<0 ? app.outfit : app.BotOutfit(index);
            const auto tint=Color::Hex(look.tee ? 0xc7a466 : look.rgb[Head]);
            const float sand[]={tint.r,tint.g,tint.b,1};
            if(index<0 || (index<int(app.botOutfits.size()) && !app.bots[index].peerId)) {
                if(Button({455,y+6,85,34},"换装",false,true,18)) {
                    menu.botSlot=index;
                    menu.draft=look;
                    menu.page=Menu::Wardrobe;
                }
            }
            Fill({24,y+9,28,28},ink,14);
            Fill({26,y+11,24,24},sand,12);
            Fill({35,y+16,4,10},ink,2);
            Fill({42,y+16,4,10},ink,2);
            Text({70,y,380,46},name,22,index<0 ? gold : white,0);
            Text({530,y,240,46},kind);
            std::string state=spectator ? "旁观" : "游戏中";
            if(!spectator && respawn>0) state=std::to_string(int(std::ceil(respawn)))+" 秒后重生";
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
            Text({352,y,710,44},value,23,white,0);
            ++row;
        };
        const bool online=app.network.Connected();
        detail("服务器",online ? app.network.RoomTitle() : "本地练习场");
        detail("游戏模式",online ? "联机对战" : "离线对战");
        detail("当前地图",ArenaLabel(app.arena.id));
        detail("客户端版本",Version);
        detail("玩家人数",std::to_string(OtherPlayers()+1-observers)+" 人游戏中    "+
               std::to_string(observers)+" 人旁观");
        detail("游戏时间",std::to_string(elapsed/60)+(elapsed%60<10 ? ":0" : ":")+std::to_string(elapsed%60));
        detail("投票规则",online ? "每人一票，投出后不可修改，机器人不参与表决" :
                                "只有本地玩家可以投票，机器人不参与表决");
    }

    void Backpack()
    {
        constexpr float board[]={.052f,.083f,.133f,.99f},stage[]={.16f,.24f,.34f,1};
        constexpr float cell[]={.114f,.168f,.239f,1},teal[]={.042f,.452f,.414f,1},mint[]={.44f,1,.87f,1};
        constexpr float hint[]={.82f,.9f,1,1};
        const bool available=!app.spectator && app.respawn<=0;
        const bool supported=!app.network.Connected() || app.modular;
        Fill({0,51,width,528},board,12);
        Text({23,65,215,42},"武器背包",32,white,0);
        if(Button({695,65,181,39},"模块组装",!menu.stock,true,26,cell)) menu.stock=false;
        if(Button({886,65,187,39},"常规武器",menu.stock,true,26,cell)) menu.stock=true;
        if(menu.stock) {
            Text({222,65,450,42},"选择已拥有的武器直接装备",24,hint,0);
            for(int w=0;w<WeaponCount;w++) {
                const float x=23+w%4*265.f,y=125+w/4*75.f;
                const bool owned=app.Owns(w);
                const std::string label=std::string(1,WeaponKeys[w])+"   "+WeaponLabels[w];
                if(Button({x,y,254,63},label,w==app.weapon,available && owned,27,owned ? teal : cell)) {
                    app.Select(w);
                    if(app.network.Connected()) app.pendingSlot=w+1;
                    app.SetPaused(false);
                    return;
                }
                if(owned && MaxAmmo(w)>0) Text({x+205,y+1,46,27},std::to_string(app.ammo[w]),22,w==app.weapon ? ink : white);
            }
            if(Button({23,510,251,45},"打开武器库   F9",false,true,25,cell)) {
                menu.page=Menu::Armory;
                menu.angle=.27f;
            }
            Text({308,510,745,45},"灰色武器尚未拾取。滚轮切换已装备或已保存的武器。",24,hint,0);
            return;
        }
        Text({222,65,440,42},"选择槽位，再搭配主体和部件",24,hint,0);
        auto &slots=app.blueprints;
        for(int i=0;i<int(slots.size());i++) {
            const float x=23+i*176.f;
            const Box card{x,116,169,68};
            bool selected=i==menu.pocket;
            Fill(card,selected ? teal : Over(card) ? hover : cell,8);
            const bool equipped=slots[i] && slots[i]==app.weapon;
            Text({x+9,117,104,29},"0"+std::to_string(i+1)+(equipped ? " 已装备" : ""),22,selected ? white : mint,0);
            Text({x+9,145,151,35},module::Name(slots[i]),24,slots[i] || selected ? white : hint,0);
            if(!paint && app.inputFrame.mousePressed[0] && Over(card)) {
                menu.pocket=i;
                if(slots[i]) {
                    menu.frame=module::Frame(slots[i]);
                    menu.tip=module::Tip(slots[i]);
                }
            }
        }
        Fill({23,198,335,362},stage,9);
        menu.previewX=left+34*scale;
        menu.previewY=top+213*scale;
        menu.previewSize=312*scale;
        if(Button({38,501,145,40},"向左旋转",false,true,25,cell)) menu.angle-=PI/6;
        if(Button({195,501,145,40},"向右旋转",false,true,25,cell)) menu.angle+=PI/6;
        Text({379,197,300,33},"01   主体",26,mint,0);
        for(int f=0;f<8;f++)
            if(Button({379+f*87.f,235,81,39},module::Frames[f],menu.frame==f,true,25,cell)) {
                menu.frame=f;
                if(f>=6 && menu.tip>=6) menu.tip=0;
            }
        const bool melee=menu.frame>=6;
        Text({379,281,300,33},melee ? "02   刀刃" : "02   枪管与核心",26,mint,0);
        for(int t=0;t<(melee ? 6 : 7);t++) {
            const float step=melee ? 116.f : 99.f;
            if(Button({379+t*step,318,step-5,39},melee ? module::Blades[t] : module::Barrels[t],
                      menu.tip==t,true,24,cell)) menu.tip=t;
        }
        const int id=module::Recipe(menu.frame,menu.tip);
        const auto stats=module::Stats(id);
        Text({28,210,325,37},module::Name(id),30);
        const char *effect[]={"实弹射击","范围爆炸","电击减速","高伤击退","瞬发光束","三次反弹","正面挥砍","环形连击"};
        const char *extra[]={"标准弹道","五发散射","精密增伤","快速连发","按住蓄力，松开发射","过载蓄力，松开发射","穿透一个目标"};
        const char *blade[]={"快速出刀","强力击退","电击减速","拉近目标","连续切割","按住蓄力，松开挥砍"};
        const char *trait=melee ? (module::Spin(id) && menu.tip==5 ? "高伤旋刃" : blade[menu.tip]) : extra[menu.tip];
        Text({379,368,694,35},std::string(effect[menu.frame])+"   /   "+trait,27,gold,0);
        auto decimal=[](float v) { auto s=std::to_string(v); return s.substr(0,s.find('.')+3); };
        const auto info="基础伤害 "+decimal(stats.damage)+(stats.pellets>1 ? " × 5" : "")+
            "     间隔 "+std::to_string(int(std::lround(stats.delay*1000)))+" ms     距离 "+decimal(stats.range)+
            (melee ? "     无限使用" : "     容量 "+std::to_string(stats.ammo));
        Text({379,407,694,32},info,25,white,0);
        if(module::Charged(id)) Text({33,453,315,30},"满蓄力 "+decimal(module::ChargeTime(id))+" 秒   伤害 × 1.55",23,mint);
        else if(!melee) Text({33,453,315,30},"停火后自动恢复弹药",23,mint);
        const bool existing=std::find(slots.begin(),slots.end(),id)!=slots.end() && slots[menu.pocket]!=id;
        Text({379,446,694,33},!supported ? "当前服务器不支持模块武器" : existing ? "这套组合已存在，保存将交换两个槽位" :
             slots[menu.pocket]==id ? "已保存，滚轮可切换到此武器" : "保存会更新当前槽位，未保存的预览不影响装备",23,hint,0);
        if(Button({379,501,128,42},"清空槽位",false,supported && slots[menu.pocket]!=0,25,cell))
            app.EditPack(menu.pocket,0,false);
        if(Button({518,501,168,42},"保存搭配",false,supported,25,cell))
            app.EditPack(menu.pocket,id,false);
        if(Button({697,501,375,42},"保存并装备",false,supported && available,27,teal)) {
            app.EditPack(menu.pocket,id,true);
            app.SetPaused(false);
        }
    }

    void Armory()
    {
        constexpr const char *tips[]={
            "电弧会跳向附近的第二个目标","直线飞行，命中后产生爆炸冲击","最多反弹三次，每次反弹增加伤害",
            "按住左键持续切割近处目标","短距离连续喷火","命中或到时爆炸，向周围散射五枚碎片",
            "快速投出旋转飞镖","将命中的目标拉向自己","连续喷射冰晶，命中后短暂减速",
            "发射旋转锯片，可反弹一次","高伤害近战斩击","大范围横扫，能击中侧面的敌人",
            "重击并大幅击退目标","飞回手中可回收一发弹药","近距离快速连击"
        };
        static_assert(std::size(tips)==WeaponCount-ArcPistol);
        constexpr float paper[]={.07f,.095f,.15f,.98f},stage[]={.24f,.35f,.46f,1};
        constexpr float teal[]={.065f,.48f,.43f,1};
        Fill({0,51,width,516},paper,12);
        Fill({16,67,373,484},stage,10);
        menu.previewX=left+22*scale;
        menu.previewY=top+101*scale;
        menu.previewSize=360*scale;
        const bool online=app.network.Connected() || app.network.Connecting();
        Text({410,72,400,41},"NINSLASH    /    武器库",26,cream,0);
        if(Button({865,72,201,40},"模块背包   I",false,true,20)) { app.OpenPack(); return; }
        for(int w=ArcPistol;w<WeaponCount;w++) {
            const int i=w-ArcPistol;
            const std::string name=std::string(1,WeaponKeys[w])+"   "+WeaponLabels[w];
            if(Button({410+i%3*223.f,128+i/3*53.f,212,44},name,menu.weapon==w,true,20,
                      app.Owns(w) ? teal : dark)) menu.weapon=w;
        }
        const int w=menu.weapon;
        Text({16,80,373,38},WeaponLabels[w],26);
        Text({16,418,373,30},MaxAmmo(w)<0 ? "近战  /  无限使用" :
             "弹药容量   "+std::to_string(MaxAmmo(w)),21,cream);
        if(Button({44,482,144,42},"向左旋转",false,true,18)) menu.angle-=PI/6;
        if(Button({216,482,144,42},"向右旋转",false,true,18)) menu.angle+=PI/6;
        Text({410,398,654,39},tips[w-ArcPistol],22,gold,0);
        Text({410,443,654,33},online ? "联机时需先拾取武器，绿色表示已拥有" :
             "本地练习可直接装备，按对应键或滚轮切换",19,cream,0);
        if(Button({410,498,180,42},"返回")) {
            if(app.home) app.SetPaused(false);
            else menu.page=Menu::Game;
            return;
        }
        const bool enabled=!app.spectator && app.respawn<=0 && (!online || app.Owns(w));
        if(Button({602,498,466,42},app.spectator ? "旁观中" : app.respawn>0 ? "等待重生" :
                  !enabled ? "尚未拾取" : online || Melee(w) ? "装备" : "装备并补满弹药",false,enabled,21,teal)) {
            if(!online) app.ammo[w]=MaxAmmo(w);
            app.Select(w);
            if(app.home && !app.canResume) app.allWeapons=true;
            if(online) app.pendingSlot=w+1;
            app.SetPaused(false);
        }
    }

    void Wardrobe()
    {
        static constexpr const char *categories[]={"头型","发型帽子","眼睛","面具","身体","手套","鞋子"};
        static constexpr const char *names[PartCount][20]={
            {"默认","外星人","大耳朵","骷髅","装甲","机器人"},
            {"默认","无","短发","休闲","博士","斜刘海","礼帽","双角","军帽","眼镜帽","学者","毛线帽","冬帽","斗笠","虎耳"},
            {"默认","外星","异瞳","青光","斜眼","护镜一","护镜二","护镜三","空洞","幻彩","无","机械一","机械二","机械三","机械四","半机械","骷髅","睡眼","方眼","僵尸"},
            {"无","布面罩","防毒面罩","铁面罩","呼吸器","战术面罩"},
            {"默认","腰带","装甲","机器人","简装","骷髅"},
            {"默认","骨爪","灰手套","机械手"},
            {"默认","骨靴","机械靴"}
        };
        constexpr float paper[]={.07f,.095f,.15f,.97f}, stage[]={.24f,.35f,.46f,1};
        constexpr float teal[]={.065f,.48f,.43f,1};
        auto &look=menu.draft;
        const bool bot=menu.botSlot>=0;
        const std::string title=bot ? "机器人 "+std::to_string(menu.botSlot+1)+"  ·  本机预览" : "我的角色  ·  3D 预览";
        Fill({0,51,width,516},paper,12);
        Fill({16,67,373,484},stage,10);
        Text({16,77,373,30},title,22);
        menu.previewX=left+22*scale;
        menu.previewY=top+106*scale;
        menu.previewSize=360*scale;
        auto slider=[&](Box b,Menu::Slider id,float value) {
            if(!paint && (menu.dragging==id || (app.inputFrame.mousePressed[0] && Over(b)))) {
                menu.dragging=id;
                value=std::clamp(((app.inputFrame.cursorX-left)/scale-b.x)/b.w,0.f,1.f);
            }
            Fill({b.x,b.y+12,b.w,7},dark,3);
            if(value>0) Fill({b.x,b.y+12,b.w*value,7},gold,3);
            Fill({b.x+b.w*value-7,b.y+5,14,21},cream,6);
            return value;
        };
        Text({26,478,70,32},"旋转",19);
        menu.angle=(slider({105,478,249,32},Menu::Rotate,menu.angle/(2*PI)+.5f)-.5f)*2*PI;
        Text({26,512,350,29},"拖动滑块查看正面与背面",17,cream);
        const Outfit presets[]={Outfit{},Outfit::Robo(),Outfit::Tee(),app.custom};
        const char *labels[]={"默认","机器人","原版 Tee","我的搭配"};
        for(int i=0;i<4;i++)
            if(Button({410+i*166.f,69,158,37},labels[i],look==presets[i] && (i!=3 || app.custom!=Outfit{}),true,20))
                look=presets[i];
        for(int i=0;i<PartCount;i++)
            if(Button({410+i*95.f,121,88,39},categories[i],!look.tee && menu.part==i,true,18)) {
                menu.part=i;
                look.tee=false;
            }
        const int which=menu.part;
        if(look.tee) {
            Text({410,236,656,46},"选择任意部位开始搭配 Ninslash 角色",23,cream);
        } else {
            for(int i=0;i<PartSizes[which];i++)
                if(Button({410+(i%5)*133.f,175+(i/5)*36.f,126,31},names[which][i],look.part[which]==i,true,18))
                    look.part[which]=i;
            auto &rgb=look.rgb[which];
            constexpr uint32_t palette[]={0x252235,0xf4f0e8,0xf4bf96,0xe85656,0xf39b42,0xfadc61,0x91cf66,0x33e6bd,0x55bbed,0x4464d4,0x995ed4,0xf081b3};
            auto swatch=[&](Box b,uint32_t value) {
                const float rgba[]={float(value>>16)/255,float(value>>8&255)/255,float(value&255)/255,1};
                Fill(b,rgba,5);
            };
            Text({410,328,100,32},"部位颜色",19,cream,0);
            for(int i=0;i<12;i++) {
                Box b{526+i*46.f,329,37,30};
                if(rgb==palette[i] || Over(b)) Fill({b.x-2,b.y-2,41,34},white);
                swatch(b,palette[i]);
                if(!paint && app.inputFrame.mousePressed[0] && Over(b)) rgb=palette[i];
            }
            const char *channels[]={"红","绿","蓝"};
            for(int i=0;i<3;i++) {
                const int shift=16-i*8;
                float y=370+i*36.f;
                Text({411,y,43,31},channels[i],19);
                int c=int(std::lround(255*slider({472,y,418,31},Menu::Slider(Menu::RedChannel+i),float(rgb>>shift&255)/255)));
                if(!paint) rgb=(rgb&~(255u<<shift))|(uint32_t(c)<<shift);
                Text({900,y,57,31},std::to_string(c),18);
            }
            swatch({973,376,95,91},rgb);
        }
        if(Button({410,505,157,40},"撤销修改",false,true,20)) look=bot ? app.botOutfits[menu.botSlot] : app.outfit;
        if(Button({579,505,157,40},"恢复默认",false,true,20)) look=bot ? App::DefaultBot(menu.botSlot) : Outfit{};
        if(Button({748,505,321,40},app.home ? "应用并返回主页" : "应用并返回游戏",false,true,21,teal)) {
            if(bot) app.botOutfits[menu.botSlot]=look;
            else app.ApplyOutfit(look);
            app.SaveOutfits();
            app.SetPaused(false);
        }
    }

    void Settings()
    {
        Panel(67,427,"设置");
        if(Button({34,68,268,29},app.english ? "Switch to classic Tee3D" : "切换到 Tee3D 主线",true,true,19)) {
            app.switchMode=true;
            return;
        }
        if(Button({814,68,248,29},"角色换装",false,true,19)) {
            menu.page=Menu::Wardrobe;
            menu.botSlot=-1;
            menu.draft=app.outfit;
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
            app.ApplyOutfit({});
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
            Text({0,104,width,56},VoteTitle(vote.type,vote.target,app),25,gold);
            if(online)
                Text({0,156,width,36},Tally(vote)+"       剩余 "+std::to_string(int(std::ceil(vote.remaining)))+" 秒",22);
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
        const int count=map ? int(std::size(maps))+1 : OtherPlayers();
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
            Text({32,area.y,590,area.h},name,24,selected ? ink : enabled ? white : muted,0);
            Text({655,area.y,405,area.h},note,22,selected ? ink : muted,1);
            if(selected) selectedIndex=target;
            ++row;
        };
        if(map) {
            for(ArenaId id:maps) {
                const bool current=app.arena.id==id;
                option(int(id),ArenaName(id),current ? "当前地图" :
                       id==ArenaId::DM1 ? "立体竞技场" : "测试平地",!current);
            }
            const bool current=app.arena.id==app.randomMap;
            option(int(app.randomMap),ArenaLabel(app.randomMap),current ? "当前地图" : "随机生成",!current);
            if(Button({264,footer+78,245,42},menu.editingSeed ? "种子   "+menu.seedDraft+"_" : "输入六位种子")) {
                menu.editingSeed=true;
                menu.seedDraft.clear();
                menu.ClearSelection();
                return;
            }
            if(Button({7,footer+78,245,42},"换一个随机种子")) {
                app.RollMap();
                menu.ClearSelection();
                menu.target=int(app.randomMap);
                return;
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
        Text({26,footer,762,61},valid ? VoteTitle(type,target,app) :
             map ? "请选择要更换的地图" : "请选择一名玩家",22,valid ? gold : muted,0);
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
          left((r.width-width*scale)*.5f), top(53*scale)
    {
        // Keep the cards, hit boxes and 3D viewports on one scale.
        if(menu.page==Menu::Backpack) {
            scale=std::min(r.width/1190.f,r.height/680.f);
            left=(r.width-width*scale)*.5f;
            top=(r.height-526*scale)*.5f;
        }
    }

    void Run()
    {
        if(scale<=0) return;
        if(app.home) top=(r.height-600*scale)*.5f;
        if(!app.home && !paint && app.inputFrame.mousePressed[0] && !Over(addressBox) && !Over(connectBox))
            menu.address={};
        if(app.home) { Front(); return; }
        if(paint) r.Rect(0,0,float(r.width),float(r.height),.10f,.06f,.025f,.12f);
        if(Button({(r.width-left)/scale-40,-53,40,39},"X",false,true,25,tab)) {
            app.SetPaused(false);
            return;
        }
        constexpr const char *tabs[]={"游戏","玩家","服务器信息","发起投票","设置","角色换装"};
        for(int i=0;i<6;++i) {
            float x=i==Menu::Settings ? width-179 : i==Menu::Wardrobe ? 732.f : i*183.f;
            if(Button({x,0,179,37},tabs[i],menu.page==i,true,26,tab)) {
                if(i==Menu::Wardrobe && (menu.page!=Menu::Wardrobe || menu.botSlot>=0)) {
                    menu.botSlot=-1;
                    menu.draft=app.outfit;
                }
                menu.page=Menu::Page(i);
                menu.ResetList();
                return;
            }
        }
        switch(menu.page) {
        case Menu::Game:     GamePage(); break;
        case Menu::Players:  Players(); break;
        case Menu::Server:   Server(); break;
        case Menu::Vote:     VotePage(); break;
        case Menu::Settings: Settings(); break;
        case Menu::Wardrobe: Wardrobe(); break;
        case Menu::Armory: Armory(); break;
        case Menu::Backpack: Backpack(); break;
        default: break;
        }
    }
};

} // namespace

void App::SetPaused(bool value)
{
    if(profile.open && !value) return;
    if(home && !value) {
        if(network.Connecting()) DisconnectRoom();
        menu={};
        menu.page=Menu::Home;
        inputFrame={};
        return;
    }
    if(paused==value) return;
    paused=value;
    menu.address={};
    if(paused) { console.Close(); CancelTrigger(); }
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
    auto &field=menu.address;
    if((menu.page!=Menu::Game && menu.page!=Menu::Online) || network.Connected() || network.Connecting()) field={};
    if(home && menu.page==Menu::Online && menu.creating) {
        const auto &keys=inputFrame.keysPressed;
        if(keys[VK_ESCAPE]) {
            if(network.Connecting()) DisconnectRoom();
            else menu.creating=menu.editingRoom=false;
            return;
        }
        if(menu.editingRoom && !network.Connecting()) {
            const bool ctrl=inputFrame.keysDown[VK_CONTROL];
            if(ctrl && keys['A']) menu.selectRoomName=true;
            if(!inputFrame.text.empty() || keys[VK_BACK] || keys[VK_DELETE] || (ctrl && keys['V'])) {
                if(menu.selectRoomName || keys[VK_DELETE]) menu.roomName.clear();
                menu.selectRoomName=false;
                EditLine(hwnd,inputFrame,menu.roomName);
                while(playertext::Letters(menu.roomName)>playertext::MaxLetters || menu.roomName.size()>playertext::MaxBytes) {
                    size_t i=menu.roomName.size()-1;
                    while(i && (menu.roomName[i]&0xc0)==0x80) --i;
                    menu.roomName.resize(i);
                }
            }
        }
    }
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
        if(keys[VK_RETURN]) {
            if(menu.page==Menu::Online) {
                menu.roomPage=0;
                if(network.Refresh(field.draft)) field={};
            } else SubmitAddress(*this);
            return;
        }
    }
    const bool seedPreview=home && menu.page==Menu::Start && Generated(startMap);
    const bool seedVote=!home && menu.page==Menu::Vote && menu.category==0 && !vote.active;
    if(inputFrame.mousePressed[0] || !(seedPreview || seedVote)) menu.editingSeed=false;
    if(seedPreview || seedVote) {
        if(menu.editingSeed) {
            if(inputFrame.keysPressed[VK_ESCAPE]) menu.editingSeed=false;
            else {
                EditLine(hwnd,inputFrame,menu.seedDraft);
                std::erase_if(menu.seedDraft,[](char c){ return c<'0' || c>'9'; });
                while(!menu.seedDraft.empty() && menu.seedDraft.front()=='0') menu.seedDraft.erase(0,1);
                if(menu.seedDraft.size()>=6) {
                    randomMap=ParseMap(menu.seedDraft.substr(0,6));
                    if(Generated(startMap)) startMap=randomMap;
                    if(seedVote) menu.target=int(randomMap);
                    menu.editingSeed=false;
                }
            }
            return;
        }
        if(seedPreview && inputFrame.keysPressed['R']) { RollMap(); return; }
    }
    if(home && inputFrame.keysPressed[VK_ESCAPE]) {
        if(menu.page==Menu::Home) menu.page=Menu::Quit;
        else SetPaused(false);
        return;
    }
    if(home && (menu.page==Menu::Online || menu.page==Menu::Quit)) {
        PauseMenu(*this,false).Run();
        return;
    }
    if(inputFrame.keysPressed['I']) {
        if(menu.page==Menu::Backpack) SetPaused(false);
        else OpenPack();
        return;
    }
    if(inputFrame.keysPressed[VK_F9]) {
        if(menu.page==Menu::Armory) SetPaused(false);
        else { menu.page=Menu::Armory; menu.angle=.24f; }
        return;
    }
    if(inputFrame.keysPressed[VK_ESCAPE]) {
        if(!paused) menu={};
        SetPaused(!paused);
        return;
    }
    if(!inputFrame.mouseDown[0] || inputFrame.mousePressed[0]) menu.dragging=Menu::None;
    if(home && inputFrame.keysPressed[VK_RETURN]) PauseMenu(*this,false).Run();
    else if(inputFrame.keysPressed[VK_RETURN]) SetPaused(false);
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
    const std::string seconds=std::to_string(int(std::ceil(vote.remaining)))+" 秒";
    const float right=x+w-14*s;
    r.Label(right-r.MeasureText(seconds,20*s),y+10*s,20*s,seconds,gold,1.25f*s);
    r.RoundRect(x+14*s,y+42*s,w-28*s,6*s,3*s,dark);
    r.RoundRect(x+14*s,y+42*s,(w-28*s)*std::clamp(vote.remaining/15.f,0.f,1.f),6*s,3*s,gold);
    if(online) r.Label(x+14*s,y+56*s,20*s,Tally(vote),white,1.25f*s);
    const float actions=y+(online ? 87 : 60)*s;
    if(vote.choice) {
        r.Label(x+14*s,actions,22*s,vote.choice>0 ? "已赞成" : "已反对",vote.choice>0 ? yes : no,1.25f*s);
    } else {
        r.Label(x+14*s,actions,22*s,"F3  赞成",yes,1.25f*s);
        const std::string_view against="F4  反对";
        r.Label(right-r.MeasureText(against,22*s),actions,22*s,against,no,1.25f*s);
    }
}

} // namespace ninslash
