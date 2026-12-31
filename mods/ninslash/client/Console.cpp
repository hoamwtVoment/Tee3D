#include "Console.h"
#include "Game.h"

#include <charconv>
#include <optional>

namespace ninslash {
namespace {

constexpr size_t MaxLine=192;
constexpr float DefaultSensitivity=.0032f;

struct Command {
    std::string_view name, usage, description;
};

// One table for completion, help and argument errors. Only handlers in
// Execute can affect the running demo, and no command interprets scripts.
constexpr Command Commands[]={
    {"clear","clear","Clear the output, keeping command history."},
    {"close","close","Return to the game."},
    {"connect","connect [IPv4[:port]]","Join a room. Omit the address to reuse the last one."},
    {"disconnect","disconnect","Leave the room and return to local play."},
    {"echo","echo <text>","Print text as-is."},
    {"force_vote","force_vote yes|no","RCON: decide the current vote."},
    {"fps","fps 0|1","Hide or show the frame rate."},
    {"give","give all","RCON: fill health, armor and ammo."},
    {"help","help [command]","List commands or explain one command."},
    {"kick","kick <id>","RCON: remove a player (1-8) or bot (101-104). See status."},
    {"map","map dm1|baseplate|<seed>","RCON: load the selected map."},
    {"mute","mute [0|1]","Toggle sound or set the mute switch."},
    {"mute_chat","mute_chat <id> [seconds]","RCON: mute a player's chat for 1-3600 seconds (default 60)."},
    {"rcon_auth","rcon_auth <password>","Authenticate as administrator. Password is hidden."},
    {"rcon_logout","rcon_logout","End administrator access."},
    {"reset","reset","RCON: restart the arena and reset the score."},
    {"respawn","respawn","RCON: return to spawn without resetting the match."},
    {"sensitivity","sensitivity 0.1..5","Set mouse sensitivity as a multiplier. Default: 1."},
    {"status","status","Show participant IDs, player, camera and audio settings."},
    {"tune","tune <name> [value]","Read a rule, or set it as admin. Example: tune gravity 0.35"},
    {"tune_dump","tune_dump","List current values, defaults and valid ranges."},
    {"tune_reset","tune_reset","RCON: restore all default rules."},
    {"unmute_chat","unmute_chat <id>","RCON: lift a player's chat mute."},
    {"volume","volume 0..100","Set sound volume in percent."},
    {"weapon","weapon 1..20","Select an owned weapon by its inventory number. F9 opens the arsenal."},
    {"zoom","zoom 4.65..11","Set third-person distance. Default: 6.75."}
};

std::string_view Trim(std::string_view text)
{
    while(!text.empty() && text.front()==' ') text.remove_prefix(1);
    while(!text.empty() && text.back()==' ') text.remove_suffix(1);
    return text;
}

std::string Lower(std::string_view text)
{
    std::string result(text);
    for(char &c:result) if(c>='A' && c<='Z') c=char(c-'A'+'a');
    return result;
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

void PasteLine(HWND hwnd,std::string &line,size_t &cursor)
{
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
}

const Command *Find(std::string_view name)
{
    for(const auto &item:Commands) if(item.name==name) return &item;
    return nullptr;
}

template<class T>
std::optional<T> Number(std::string_view text,T low,T high)
{
    if(text.empty()) return {};
    T value{};
    const char *end=text.data()+text.size();
    const auto result=std::from_chars(text.data(),end,value);
    // Requiring a closed interval also rejects NaN and infinity.
    if(result.ec!=std::errc{} || result.ptr!=end || !(value>=low && value<=high))
        return {};
    return value;
}

std::string Decimal(float value)
{
    char buffer[40];
    const auto result=std::to_chars(buffer,buffer+sizeof(buffer),value,std::chars_format::fixed,2);
    return result.ec==std::errc{} ? std::string(buffer,result.ptr) : "?";
}

struct Layout {
    float s,height,row;
    int rows;
    explicit Layout(const Renderer &r)
    {
        s=std::min({std::clamp(r.height/900.f,.84f,1.6f),r.width/360.f,r.height/345.f});
        height=std::min(.49f*r.height,std::max(.41f*r.height,194*s));
        row=25*s;
        rows=std::max(1,int((height-121*s)/row));
    }
};

} // namespace

void Console::Write(std::string text,Tone tone)
{
    if(log.size()>=128) log.pop_front();
    log.push_back({std::move(text),tone});
    scroll=0;
}

void Console::Notice(std::string text,bool error)
{
    Write(std::move(text),error ? Tone::Error : Tone::Result);
}

std::string Console::DisplayLine() const
{
    const size_t begin=SecretStart(line);
    if(begin==line.npos) return line;
    return line.substr(0,begin)+std::string(line.size()-begin,'*');
}

void Console::Toggle()
{
    if(open) { Close(); return; }
    open=true;
    if(!started) {
        Write("Type help for commands or help <name> for details.");
        Write("Try:   status     connect     weapon 4     zoom 6.75");
        Write("Admin commands require rcon_auth <password>. Ctrl+V pastes one line.");
        started=true;
    }
}

void Console::Close()
{
    open=false;
    Edit({});
    historyDepth=scroll=0;
    draft.clear();
}

void Console::Edit(std::string text)
{
    if(!line.empty()) SecureZeroMemory(line.data(),line.size());
    line=std::move(text);
    cursor=line.size();
    completion=-1;
}

void Console::Recall(bool older)
{
    if(SecretStart(line)!=line.npos || HasAddress(line)) return;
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

void Console::Complete(bool reverse)
{
    if(SecretStart(line)!=line.npos || HasAddress(line)) return;
    if(completion<0) prefix=Lower(Trim(line));
    constexpr int count=int(std::size(Commands));
    int next=completion<0 ? (reverse ? 0 : count-1) : completion;
    for(int i=0;i<count;++i) {
        next=(next+count+(reverse ? -1 : 1))%count;
        if(!Commands[next].name.starts_with(prefix)) continue;
        line=Commands[next].name;
        if(Commands[next].name!=Commands[next].usage) line+=' ';
        cursor=line.size();
        completion=next;
        return;
    }
}

void Console::Submit(App &app)
{
    historyDepth=0;
    draft.clear();
    const auto input=Trim(line);
    const bool address=HasAddress(input);
    if(address || Lower(input.substr(0,input.find(' ')))=="rcon_auth") {
        if(address) Write(">  connect",Tone::Prompt);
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

void Console::Execute(App &app,std::string_view text)
{
    const size_t split=text.find(' ');
    const auto name=Lower(text.substr(0,split));
    const auto arg=split==text.npos ? std::string_view{} : Trim(text.substr(split+1));
    const auto *command=Find(name);
    if(!command) {
        Write("Unknown command: "+name+".   Type help.",Tone::Error);
        return;
    }
    const auto usage=[&]{ Write("Usage: "+std::string(command->usage),Tone::Error); };
    if(command->usage==name && !arg.empty()) { usage(); return; }
    if(name=="help") {
        if(arg.empty()) {
            Write("Room       connect [IPv4[:port]]    disconnect    status    weapon 1..20");
            Write("Admin      rcon_auth <password>    rcon_logout");
            Write("RCON       give all    kick <id>    force_vote yes|no    respawn    reset    map dm1|baseplate|<seed>");
            Write("Chat        mute_chat <id> [seconds]    unmute_chat <id>");
            Write("Physics   tune <name> [value]    tune_dump    tune_reset");
            Write("View         zoom 4.65..11    sensitivity 0.1..5    fps 0|1");
            Write("Audio       volume 0..100    mute [0|1]");
            Write("Console   help [command]    echo    clear    close");
        } else if(const auto *info=Find(Lower(arg))) {
            Write(std::string(info->usage)+"    "+std::string(info->description));
        } else Write("No help for: "+std::string(arg),Tone::Error);
    } else if(name=="clear") {
        log.clear();
        scroll=0;
    } else if(name=="close") {
        Close();
    } else if(name=="connect") {
        if(app.network.Connected() || app.network.Connecting()) {
            Write("Disconnect before joining another room.",Tone::Error);
        } else if(!(arg.empty() ? app.ConnectRoom() : app.ConnectRoom(arg))) usage();
    } else if(name=="disconnect") {
        app.DisconnectRoom();
    } else if(name=="echo") {
        Write(std::string(arg));
    } else if(name=="status") {
        Write(std::string("Map  ")+ArenaLabel(app.arena.id)+(app.spectator?"    Spectator":""));
        std::string players=app.network.Id() ? "You #"+std::to_string(app.network.Id()) : "You (local)";
        for(size_t i=0;i<app.bots.size();++i) {
            const auto &bot=app.bots[i];
            if(bot.kicked) continue;
            players+=bot.peerId ? "    Player #"+std::to_string(bot.peerId) :
                                  "    Bot #"+std::to_string(101+i);
            if(bot.peerId>0 && bot.peerId<int(app.peerNames.size()) && !app.peerNames[bot.peerId].empty())
                players+=" "+app.peerNames[bot.peerId];
            if(bot.spectator) players+=" (spectator)";
        }
        Write(std::move(players));
        Write("HP "+std::to_string(int(app.health))+"    Armor "+std::to_string(int(app.armor))+
              "    "+app.WeaponName(Weapon(app.weapon))+"    Frags "+std::to_string(app.kills),Tone::Result);
        Write("Position   "+Decimal(app.player.x)+"    "+Decimal(app.player.y)+"    "+Decimal(app.player.z));
        constexpr const char *views[]={"Third person","First person","Shoulder","Front view"};
        Write(std::string(views[app.ViewMode()])+"    Zoom "+Decimal(app.cameraDistance)+
              "    Sensitivity "+Decimal(app.sensitivity/DefaultSensitivity)+"x");
        Write("Volume "+std::to_string(std::lround(100*app.volume))+"%"+(app.muted?" (muted)":"")+
              "    FPS counter "+(app.showFps?"on":"off"));
    } else if(name=="tune_dump" || (name=="tune" && arg.empty())) {
        for(const auto &p:tuning::Parameters) Write(tuning::Describe(p,app.rules));
    } else if(name=="tune") {
        const auto space=arg.find(' ');
        const auto key=Lower(arg.substr(0,space));
        if(space==arg.npos) {
            if(const auto *param=tuning::Find(key)) Write(tuning::Describe(*param,app.rules));
            else Write("Unknown tune. Type tune_dump.",Tone::Error);
        } else {
            const auto value=Trim(arg.substr(space+1));
            auto check=app.rules;
            std::string message;
            if(!tuning::Edit(check,key,value,message)) { Write(message,Tone::Error); return; }
            app.AdminCommand(name,key+" "+std::string(value));
        }
    } else if(name=="tune_reset") {
        app.AdminCommand(name,{});
    } else if(name=="rcon_auth") {
        if(arg.empty()) { usage(); return; }
        app.AdminCommand(name,arg);
    } else if(name=="kick") {
        const auto id=Number<int>(arg,1,104);
        if(!id || (*id>8 && *id<101)) { usage(); return; }
        app.AdminCommand(name,std::to_string(*id));
    } else if(name=="mute_chat" || name=="unmute_chat") {
        const auto space=arg.find(' ');
        const auto id=Number<int>(arg.substr(0,space),1,8);
        if(!id || (name=="unmute_chat" && space!=arg.npos) ||
           (space!=arg.npos && !Number<int>(Trim(arg.substr(space+1)),1,3600))) { usage(); return; }
        if(!app.network.Connected()) { Write("Join a room first.",Tone::Error); return; }
        app.AdminCommand(name,arg);
    } else if(name=="map" || name=="give" || name=="force_vote") {
        const auto value=Lower(arg);
        if((name=="map" && !ValidMap(int(ParseMap(value)))) ||
           (name=="give" && value!="all") ||
           (name=="force_vote" && value!="yes" && value!="no")) { usage(); return; }
        app.AdminCommand(name,value);
    } else if(name=="reset" || name=="respawn" || name=="rcon_logout") {
        app.AdminCommand(name,{});
    } else if(name=="weapon") {
        const auto slot=Number<int>(arg,1,WeaponCount);
        if(!slot) { usage(); return; }
        if(!app.Owns(*slot-1)) { Write("Pick it up first.",Tone::Error); return; }
        app.Select(*slot-1);
        if(app.network.Connected()) app.pendingSlot=*slot;
        Write(std::string("Selected ")+app.WeaponName(Weapon(app.weapon)),Tone::Result);
    } else if(name=="zoom") {
        const auto value=Number<float>(arg,4.65f,11.f);
        if(!value) { usage(); return; }
        app.ChangeView(app.firstPerson,*value);
        app.UpdateCamera();
        Write("Third-person distance: "+Decimal(*value),Tone::Result);
    } else if(name=="sensitivity") {
        const auto value=Number<float>(arg,.1f,5.f);
        if(!value) { usage(); return; }
        app.sensitivity=*value*DefaultSensitivity;
        Write("Mouse sensitivity: "+Decimal(*value)+"x",Tone::Result);
    } else if(name=="volume") {
        const auto value=Number<int>(arg,0,100);
        if(!value) { usage(); return; }
        app.volume=float(*value)/100;
        Write("Volume: "+std::to_string(*value)+"%"+(app.muted?" (muted)":""),Tone::Result);
    } else if(name=="mute") {
        if(!arg.empty() && arg!="0" && arg!="1") { usage(); return; }
        app.muted=arg.empty() ? !app.muted : arg=="1";
        app.audio.SetMuted(app.muted);
        Write(app.muted?"Sound muted.":"Sound unmuted.",Tone::Result);
    } else if(name=="fps") {
        if(arg!="0" && arg!="1") { usage(); return; }
        app.showFps=arg=="1";
        Write(app.showFps?"FPS counter on.":"FPS counter off.",Tone::Result);
    }
}

void Console::Update(App &app,const InputFrame &frame)
{
    if(!open) return;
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

void Console::Draw(App &app)
{
    if(!open) return;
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
    r.RoundRect(left,11*s,34*s,26*s,7*s,ice);
    r.Label(left+7*s,12*s,21*s,">_",input);
    r.Label(left+46*s,10*s,26*s,"Game console",white);
    rightLabel("Up / Down  History      Tab  Complete      PgUp / PgDn  Scroll      F1  Close",14,18,muted);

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
    r.Label(left,field+8*s,25*s,">",ice);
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
        if(text.empty()) hint="  Enter a command...";
        else for(const auto &cmd:Commands) {
            if(!cmd.usage.starts_with(token)) continue;
            hint=cmd.usage.substr(text.size());
            break;
        }
        if(!hint.empty() && caret+r.MeasureText(hint,size)<room)
            r.Label(x+caret+2*s,field+11*s,size,hint,muted);
    }
    r.RoundRect(x+caret,field+10*s,2*s,24*s,s,ice);
    r.Rect(0,h-2*s,w,2*s,.33f,.82f,1);
}

} // namespace ninslash
