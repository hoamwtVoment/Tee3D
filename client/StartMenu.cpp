#include "StartMenu.h"
#include "Localization.h"
#include "Game.h"
#include "Version.h"

namespace tee {

void StartMenu::Open(App &app)
{
    if(app.network.Connecting()) app.DisconnectRoom();
    page=Home;
    choice=0;
    app.menu={};
    app.SetPaused(true);
    app.inputFrame={};
}

bool StartMenu::SyncRoom(App &app)
{
    if(app.profile.open || app.console.open || app.menu.page==Menu::ConfirmCredits) return false;
    if(Active() && app.network.Connected()) {
        // Do not hand mouse capture to gameplay until a real snapshot arrives.
        page=Closed;
        returnFromRoom=true;
        app.menu={};
        app.SetPaused(false);
        return true;
    }
    if(returnFromRoom && !app.network.Connected() && !app.network.Connecting()) {
        returnFromRoom=false;
        // Disconnecting to visit the gallery should still return to About.
        const bool about=app.paused && app.menu.page==Menu::About;
        Open(app);
        if(about) {
            page=Section;
            app.menu.page=Menu::About;
        }
        return true;
    }
    if(Active() && app.network.Connecting() && (AtHome() || app.menu.page!=Menu::Game)) {
        // An F1 connection has the same cancel/status UI as a button click.
        page=Section;
        app.menu={};
    }
    return false;
}

void StartMenu::Panel(App &app,bool draw)
{
    auto &r=app.r;
    const auto &input=app.inputFrame;
    const auto &key=input.keysPressed;
    const float s=std::min(r.width/1160.f,r.height/720.f);
    if(s<=0) return;
    const float left=(r.width-1096*s)*.5f,top=(r.height-636*s)*.5f;
    const float mx=(input.cursorX-left)/s,my=(input.cursorY-top)/s;
    constexpr float shade[]={.015f,.046f,.095f,.32f}, navy[]={.045f,.102f,.17f,.94f};
    constexpr float tile[]={.12f,.215f,.31f,1}, hover[]={.18f,.33f,.44f,1};
    constexpr float gold[]={1,.752f,.22f,1}, warm[]={1,.852f,.405f,1}, ink[]={.08f,.11f,.14f,1};
    constexpr float white[]={1,1,1,1}, light[]={.7f,.815f,.92f,1}, mint[]={.44f,.96f,.83f,1};
    auto box=[&](float x,float y,float w,float h,float radius,const float *color) {
        r.RoundRect(left+x*s,top+y*s,w*s,h*s,radius*s,color);
    };
    auto text=[&](float x,float y,float size,std::string_view label,const float *color,float align=0.f) {
        r.Label(left+x*s-r.MeasureText(label,size*s)*align,top+y*s,size*s,label,color);
    };
    if(draw) {
        box(0,8,422,628,30,shade);
        box(0,0,422,628,30,navy);
        const float split=209+(r.MeasureText("TEE",86*s)-r.MeasureText("3D",86*s))/(2*s);
        text(split-4,32,86,"TEE",white,1);
        text(split+4,32,86,"3D",gold);
        box(38,144,42,3,1.5f,mint);
        text(211,134,19,"T E E W O R L D S   /   3 D",mint,.5f);
        box(342,144,42,3,1.5f,mint);
        const float nameWidth=r.MeasureText(app.profile.name,19*s);
        const float nameSize=nameWidth>265*s ? 19*265*s/nameWidth : 19.f;
        text(34,576,nameSize,app.profile.name,white);
        text(388,576,19,Version,light,1);
        const auto notice=app.network.Status();
        if(!notice.empty()) {
            const float width=r.MeasureText(notice,21*s);
            const float size=width>525*s ? 21*525*s/width : 21.f;
            box(487,566,584,54,13,navy);
            text(779,593-size*.5f,size,notice,gold,.5f);
        }
    }
    enum Action { Local, Online, Direct, Settings, About, Quit, Count };
    if(!draw) {
        if(key[VK_DOWN] || key[VK_RIGHT] || key[VK_TAB]) choice=(choice+1)%Count;
        if(key[VK_UP] || key[VK_LEFT]) choice=(choice+Count-1)%Count;
    }
    int hit=-1;
    auto button=[&](Action id,float x,float y,float w,std::string_view label) {
        const bool hot=mx>=x && mx<x+w && my>=y && my<y+60;
        if(!draw) {
            if(hot && input.mousePressed[0]) hit=id;
            return;
        }
        const bool primary=id==Local;
        box(x,y+4,w,60,14,shade);
        box(x,y,w,60,14,primary ? (hot ? warm : gold) : (hot ? hover : tile));
        text(x+w*.5f,y+17,24,i18n::Tr(label),primary ? ink : white,.5f);
        if(choice==id) box(x+13,y+21,4,18,2,primary ? ink : mint);
    };
    button(Local,30,186,362,playedLocal ? "继续本地游戏" : "本地游戏");
    button(Online,30,260,362,"服务器列表");
    button(Direct,30,334,362,"直接连接");
    button(Settings,30,408,175,"设置");
    button(About,217,408,175,"关于");
    button(Quit,30,482,362,"退出游戏");
    if(draw) return;
    if(key[VK_RETURN]) hit=choice;
    if(hit<0) return;
    if(hit==Quit) {
        if(app.hwnd) PostMessageW(app.hwnd,WM_CLOSE,0,0);
        return;
    }
    if(hit==Local) {
        page=Closed;
        playedLocal=true;
        app.SetPaused(false);
        app.UpdateCamera();
        return;
    }
    page=Section;
    auto &menu=app.menu;
    menu={};
    if(hit==Online) {
        menu.page=Menu::Browser;
        app.console.Notice(i18n::Format("服务器列表请求：UDP {0}",{ServerAddress::Master()}));
        app.browser.Refresh(ServerAddress::Master());
    } else if(hit==Settings) menu.page=Menu::Settings;
    else if(hit==About) menu.page=Menu::About;
    else menu.page=Menu::Game;
    app.inputFrame={};
}

} // namespace tee
