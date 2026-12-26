#include "Console.h"
#include "Game.h"
#include "ClearMemory.h"
#include "Localization.h"

#include "ConsoleCommands.h"
#ifndef _WIN32
#include <SDL.h>
#endif

namespace tee {
namespace {
using namespace commands;
constexpr size_t MaxLine=192;

// A single registry per scope drives dispatch, help, hints and Tab completion.
Registry MakeRegistry(bool remote)
{
    Registry entries{
        {"clear","clear","Clear the output, keeping command history.",
            [](App &,ConsolePage &page,std::string_view) { page.ClearLog(); return true; }},
        {"close","close","Return to the game.",
            [](App &app,ConsolePage &,std::string_view) { app.console.Close(); return true; }},
        {"help","help [command]","List commands or explain one command.",
            [](App &,ConsolePage &page,std::string_view arg) { page.Help(arg); return true; }}
    };
    RegisterStatus(entries);
    if(remote) RegisterAdmin(entries);
    else {
        RegisterPlayer(entries);
        RegisterGraphics(entries);
    }
    std::sort(entries.begin(),entries.end(),[](const Command &a,const Command &b){return a.name<b.name;});
    return entries;
}

const Registry &Commands(ConsolePage::Mode mode)
{
    static const auto local=MakeRegistry(false),remote=MakeRegistry(true);
    static const Registry empty;
    if(mode==ConsolePage::Mode::Local) return local;
    if(mode==ConsolePage::Mode::Admin) return remote;
    return empty;
}

// Do not lowercase, autocomplete, or save the password. Keep the offset in
// the original line so an edit cannot turn a password into a visible command.
size_t SecretStart(std::string_view text)
{
    const size_t start=text.find_first_not_of(' ');
    constexpr std::string_view auth="rcon_auth ";
    if(start==text.npos || Lower(text.substr(start,auth.size()))!=auth) return text.npos;
    return start+auth.size();
}

// Addresses remain editable, but never copy one into a draft, completion
// prefix, submitted command history or the console log.
bool HasAddress(std::string_view text)
{
    constexpr std::string_view prefix="connect ";
    return Lower(Trim(text).substr(0,prefix.size()))==prefix;
}

void PasteLine(NativeWindow hwnd,std::string &line,size_t &cursor)
{
#ifdef _WIN32
    if(!hwnd || !OpenClipboard(hwnd)) return;
    if(HANDLE data=GetClipboardData(CF_UNICODETEXT)) {
        const size_t capacity=GlobalSize(data)/sizeof(wchar_t);
        if(auto *chars=static_cast<const wchar_t*>(GlobalLock(data))) {
            // Never paste a second command or treat a clipboard newline as Enter.
            for(size_t i=0;i<capacity && line.size()<MaxLine;++i) {
                if(chars[i]<32 || chars[i]>126) break;
                line.insert(cursor++,1,static_cast<char>(chars[i]));
            }
            GlobalUnlock(data);
        }
    }
    CloseClipboard();
#else
    if(!hwnd) return;
    if(char *text=SDL_GetClipboardText()) {
        for(const char *c=text;*c>=32 && *c<=126 && line.size()<MaxLine;++c)
            line.insert(cursor++,1,*c);
        SDL_free(text);
    }
#endif
}

const Command *Find(ConsolePage::Mode mode,std::string_view name)
{
    for(const auto &item:Commands(mode)) if(item.name==name) return &item;
    return nullptr;
}

struct Layout {
    float s,height,row;
    int rows;
    explicit Layout(const Renderer &r)
    {
        s=std::min({std::clamp(r.height/900.f,.84f,1.6f),r.width/360.f,r.height/345.f});
        // F1 is an activity console first, not a one-line command prompt.
        // Keep enough vertical history for chat and network events while
        // retaining the input bar at the bottom on small windows.
        height=std::min(.72f*r.height,std::max(.58f*r.height,360*s));
        row=25*s;
        rows=std::max(1,int((height-121*s)/row));
    }
};

} // namespace

void ConsolePage::Write(std::string text,Tone tone)
{
    if(log.size()>=128) log.pop_front();
    log.push_back({std::move(text),tone});
    scroll=0;
}

void ConsolePage::Notice(std::string text,bool error)
{
    Write(std::move(text),error ? Tone::Error : Tone::Result);
}

std::string ConsolePage::DisplayLine() const
{
    if(Locked()) return std::string(line.size(),'*');
    const size_t begin=SecretStart(line);
    if(begin==line.npos) return line;
    return line.substr(0,begin)+std::string(line.size()-begin,'*');
}

void Console::Show(bool admin)
{
    if(open && remoteActive!=admin) Active().ClearInput();
    open=true;
    remoteActive=admin;
    Active().Show();
}

void Console::Close()
{
    Active().ClearInput();
    open=false;
}

void Console::ResetRemote()
{
    remote.ClearInput();
    remote=ConsolePage(Mode::Password);
    if(open && remoteActive) remote.Show();
}

void Console::RemoteNotice(std::string text)
{
    // Legacy rooms report the handshake via private notices. This is
    // editor state only; authorization always belongs to the room.
    bool error=false;
    if(text=="RCON authenticated.") remote.SetMode(Mode::Admin);
    else if(text=="RCON logged out.") remote.SetMode(Mode::Password);
    else if(text=="RCON rejected." || text=="Please wait before trying again." ||
            text.starts_with("Admin only.")) {
        remote.SetMode(Mode::Password);
        error=true;
    }
    remote.Notice(std::move(text),error);
}

void ConsolePage::Show()
{
    if(started) return;
    if(mode==Mode::Local) {
        Write(i18n::Text("输入 help 查看命令，输入 help <命令名> 查看说明。"));
        Write(i18n::Text("示例：status     connect     weapon 4     zoom 6.75"));
        Write(i18n::Text("F2 打开远程控制台，Ctrl+V 粘贴一行。"));
        Write(i18n::Text("F1 同时记录房间、网络、加入游戏和聊天事件。"));
    } else {
        Write(i18n::Text("请输入管理员密码。密码不会保存。"));
        Write(i18n::Text("登录后输入 help 查看命令，输入 rcon_logout 退出登录。"));
    }
    started=true;
}

void ConsolePage::ClearInput()
{
    Edit({});
    historyDepth=scroll=0;
    draft.clear();
    prefix.clear();
}

void ConsolePage::SetMode(Mode value)
{
    ClearInput();
    mode=value;
    if(Locked()) history.clear();
}

void ConsolePage::Edit(std::string text)
{
    if(!line.empty()) ClearMemory(line.data(),line.size());
    line=std::move(text);
    cursor=line.size();
    completion=-1;
}

void ConsolePage::Recall(bool older)
{
    if(Locked() || SecretStart(line)!=line.npos || HasAddress(line)) return;
    if(older) {
        if(historyDepth==history.size()) return;
        if(historyDepth==0) draft=line;
        ++historyDepth;
    } else {
        if(!historyDepth) return;
        --historyDepth;
    }
    Edit(historyDepth ? history[history.size()-historyDepth] : draft);
}

void ConsolePage::Complete(bool reverse)
{
    if(Locked() || SecretStart(line)!=line.npos || HasAddress(line)) return;
    if(completion<0) prefix=Lower(Trim(line));
    const auto &entries=Commands(mode);
    const int count=int(entries.size());
    int next=completion<0 ? (reverse ? 0 : count-1) : completion;
    for(int i=0;i<count;++i) {
        next=(next+count+(reverse ? -1 : 1))%count;
        if(!entries[next].name.starts_with(prefix)) continue;
        line=entries[next].name;
        if(entries[next].name!=entries[next].usage) line+=' ';
        cursor=line.size();
        completion=next;
        return;
    }
}

void ConsolePage::Submit(App &app)
{
    historyDepth=0;
    draft.clear();
    const auto input=Trim(line);
    if(mode==Mode::Password) {
        // Accept raw passwords and the former one-line paste format.
        const auto offset=SecretStart(input);
        const auto password=offset==input.npos ? input : Trim(input.substr(offset));
        if(!password.empty()) app.AdminCommand("rcon_auth",password);
        Edit({});
        return;
    }
    if(mode==Mode::Pending) return;
    if(SecretStart(input)!=input.npos || Lower(input)=="rcon_auth") {
        Edit({});
        Write(mode==Mode::Local ? "Use F2 to authenticate." : "Already authenticated.",Tone::Error);
        return;
    }
    if(HasAddress(input)) {
        Write(">  connect",Tone::Prompt);
        Execute(app,input);
        Edit({});
        return;
    }
    const std::string text(input);
    Edit({});
    if(text.empty()) return;
    if(history.empty() || history.back()!=text) {
        if(history.size()>=64) history.pop_front();
        history.push_back(text);
    }
    Write(">  "+text,Tone::Prompt);
    Execute(app,text);
}

void ConsolePage::Help(std::string_view arg)
{
    if(arg.empty()) {
        std::string row;
        for(const auto &item:Commands(mode)) {
            if(row.size()+item.name.size()>55) { Write(std::move(row)); row.clear(); }
            if(!row.empty()) row+="    ";
            row+=item.name;
        }
        if(!row.empty()) Write(std::move(row));
    } else if(const auto *info=Find(mode,Lower(arg))) {
        Write(std::string(info->usage)+"    "+std::string(info->description));
    } else Write("No help for: "+std::string(arg),Tone::Error);
}

void ConsolePage::Execute(App &app,std::string_view text)
{
    const size_t split=text.find(' ');
    const auto name=Lower(text.substr(0,split));
    const auto arg=split==text.npos ? std::string_view{} : Trim(text.substr(split+1));
    const auto *command=Find(mode,name);
    if(!command) {
        Write("Unknown command: "+name+".   Type help.",Tone::Error);
        return;
    }
    if((command->usage==name && !arg.empty()) || !command->run(app,*this,arg))
        Write("Usage: "+std::string(command->usage),Tone::Error);
}

void ConsolePage::Update(App &app,const InputFrame &frame)
{
    if(mode==Mode::Pending) return;
    const auto &key=frame.keysPressed;
    const bool ctrl=frame.keysDown[VK_CONTROL];
    const int page=std::max(1,Layout(app.r).rows-1);
    const int delta=(key[VK_PRIOR]-key[VK_NEXT])*page+frame.wheel/WHEEL_DELTA*3;
    if(delta) scroll=size_t(std::max(0,int(scroll)+delta));
    if(ctrl && key['L']) { log.clear(); scroll=0; }
    if(key[VK_UP]) Recall(true);
    if(key[VK_DOWN]) Recall(false);
    const size_t secret=SecretStart(line);
    const size_t first=secret==line.npos || line.size()==secret ? 0 : secret;
    cursor=std::max(cursor,first);
    if(key[VK_LEFT] && cursor>first) --cursor;
    if(key[VK_RIGHT] && cursor<line.size()) ++cursor;
    if(ctrl && key['U']) Edit({});
    if(key[VK_BACK] && cursor>first) {
        const auto last=cursor;
        if(ctrl) {
            while(cursor>first && line[cursor-1]==' ') --cursor;
            while(cursor>first && line[cursor-1]!=' ') --cursor;
        } else --cursor;
        line.erase(cursor,last-cursor);
    }
    if(key[VK_DELETE] && cursor<line.size()) line.erase(cursor,1);
    if(ctrl && key['V']) {
        PasteLine(app.hwnd,line,cursor);
        completion=-1;
    }
    for(char c:frame.text) {
        if(c<' ' || c>'~' || line.size()>=MaxLine) continue;
        line.insert(cursor++,1,c);
    }
    if(!frame.text.empty() || key[VK_BACK] || key[VK_DELETE] || key[VK_LEFT] ||
       key[VK_RIGHT] || key[VK_HOME] || key[VK_END])
        completion=-1;
    if(key[VK_HOME]) cursor=std::min(first,line.size());
    if(key[VK_END]) cursor=line.size();
    if(key[VK_TAB]) Complete(frame.keysDown[VK_SHIFT]);
    if(key[VK_RETURN]) Submit(app);
}

void ConsolePage::Draw(App &app)
{
    auto &r=app.r;
    const Layout ui(r);
    const float s=ui.s, w=float(r.width), h=ui.height;
    const float left=24*s, size=20*s, field=h-58*s;
    constexpr float white[]={.95f,.98f,1,1}, muted[]={.61f,.72f,.84f,1};
    constexpr float ice[]={.33f,.82f,1,1}, mint[]={.49f,.93f,.75f,1};
    constexpr float peach[]={1,.75f,.42f,1}, red[]={1,.52f,.49f,1};
    constexpr float input[]={.14f,.22f,.323f,.94f};
    auto rightLabel=[&](std::string_view text,float y,float font,const float *color) {
        const float width=r.MeasureText(text,font*s);
        if(width<w-254*s) r.Label(w-left-width,y*s,font*s,text,color);
    };

    r.Rect(0,h,w,5*s,.02f,.05f,.11f,.15f);
    r.Rect(0,0,w,h,.04f,.083f,.15f,.93f);
    r.Rect(0,0,w,48*s,.105f,.17f,.257f,.94f);
    const bool remote=mode!=Mode::Local;
    const auto accent=remote ? peach : ice;
    r.RoundRect(left,11*s,34*s,26*s,7*s,accent);
    r.Label(left+6*s,12*s,21*s,remote?"F2":"F1",input);
    r.Label(left+46*s,10*s,26*s,i18n::Tr(!remote?"本地控制台":
            app.network.Connected()?"远程 RCON":"离线 RCON"),white);
    rightLabel(i18n::Tr(Locked() ? "回车  认证      F1  本地      F2  关闭" :
               remote ? "Tab  补全      F1  本地      F2  关闭" :
               "Tab  补全      F2  RCON      F1  关闭"),14,18,muted);

    // Use the actual proportional advances, not an assumed glyph width.
    // Each entry stays unwrapped in history so resizing is lossless.
    auto fit=[&](std::string_view text,float width) {
        size_t n=0;
        while(n<text.size()) {
            // Room and vote messages can contain Chinese: never split a
            // multibyte UTF-8 glyph when wrapping the console log.
            size_t end=n+1;
            while(end<text.size() && (text[end]&0xc0)==0x80) ++end;
            width-=r.MeasureText(text.substr(n,end-n),size);
            if(width<0 && n) break;
            n=end;
        }
        return n;
    };
    struct Row { std::string_view text; Tone tone; };
    std::vector<Row> rows;
    for(const auto &entry:log) {
        std::string_view rest=entry.text;
        do {
            size_t n=std::max<size_t>(1,fit(rest,w-left*2));
            if(n<rest.size()) {
                const auto space=rest.rfind(' ',n);
                if(space!=rest.npos && space>n/2) n=space+1;
            }
            rows.push_back({rest.substr(0,n),entry.tone});
            rest.remove_prefix(std::min(n,rest.size()));
        } while(!rest.empty());
    }
    const int pages=std::max(0,int(rows.size())-ui.rows);
    scroll=std::min(scroll,size_t(pages));
    const int bottom=int(rows.size()-scroll);
    const int start=std::max(0,bottom-ui.rows);
    for(int i=start;i<bottom;++i) {
        const auto &item=rows[i];
        const auto *color=item.tone==Tone::Error ? red : item.tone==Tone::Prompt ? peach :
                          item.tone==Tone::Result ? mint : white;
        r.Label(left,57*s+(i-start)*ui.row,size,item.text,color);
    }
    if(pages>0) {
        const float track=ui.row*ui.rows;
        const float thumb=std::max(14*s,track*ui.rows/float(rows.size()));
        const float y=57*s+(track-thumb)*(1-float(scroll)/pages);
        r.RoundRect(w-10*s,y,4*s,thumb,2*s,muted);
    }
    r.RoundRect(14*s,field,w-28*s,44*s,11*s,input);
    r.Label(left,field+8*s,25*s,">",accent);
    const float x=left+24*s, room=w-x-31*s;
    const auto display=DisplayLine();
    const std::string_view text=display;
    size_t first=cursor;
    float caret=0;
    while(first) {
        const float step=r.MeasureText(text.substr(first-1,1),size);
        if(caret+step>room) break;
        --first;
        caret+=step;
    }
    const auto tail=text.substr(first);
    const auto visible=tail.substr(0,fit(tail,room));
    r.Label(x,field+11*s,size,visible,white);
    if(cursor==text.size() && !first) {
        const auto token=Lower(text);
        std::string_view hint;
        if(mode==Mode::Pending) hint=i18n::Tr("  等待服务器响应…");
        else if(mode==Mode::Password && text.empty()) hint=i18n::Tr("  输入密码…");
        else if(text.empty()) hint=i18n::Tr("  输入命令…");
        else for(const auto &cmd:Commands(mode)) {
            if(!cmd.usage.starts_with(token)) continue;
            hint=cmd.usage.substr(text.size());
            break;
        }
        if(!hint.empty() && caret+r.MeasureText(hint,size)<room)
            r.Label(x+caret+2*s,field+11*s,size,hint,muted);
    }
    r.RoundRect(x+caret,field+10*s,2*s,24*s,s,accent);
    r.Rect(0,h-2*s,w,2*s,accent[0],accent[1],accent[2]);
}

} // namespace tee
